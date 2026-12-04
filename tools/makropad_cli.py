"""Testwerkzeug fuer das App-Protokoll des Makropads (bis die richtige App fertig ist).

Aufruf (aus dem Projektordner, serieller Monitor vorher schliessen):
    python tools/makropad_cli.py info
    python tools/makropad_cli.py settings                      # anzeigen
    python tools/makropad_cli.py settings brightness=40 leds=20 screensaver_s=30 scroll_reverse=false
    python tools/makropad_cli.py macros                        # anzeigen
    python tools/makropad_cli.py macros-set makros.json        # Datei mit [{"name", "symbol", "mods", "key"}]
    python tools/makropad_cli.py run 2                         # Makro Nr. 2 ausfuehren
    python tools/makropad_cli.py gifs
    python tools/makropad_cli.py gif-off name.gif | gif-on name.gif
    python tools/makropad_cli.py upload pfad/zu/bild.gif
    python tools/makropad_cli.py download name.gif ziel.gif
    python tools/makropad_cli.py delete name.gif
    python tools/makropad_cli.py --port COM5 info              # Port selbst angeben

Benoetigt pyserial (in der PlatformIO-Python-Umgebung bereits enthalten).
"""

import base64
import json
import os
import sys
import time

import serial
from serial.tools import list_ports

ESPRESSIF_VID = 0x303A


def find_port():
    ports = list(list_ports.comports())
    for p in ports:
        if "makropad" in (p.product or "").lower() or "makropad" in (p.description or "").lower():
            return p.device
    for p in ports:
        if p.vid == ESPRESSIF_VID:
            return p.device
    sys.exit("Makropad nicht gefunden. Ports: " + ", ".join(p.device for p in ports))


class Device:
    def __init__(self, port):
        self.ser = serial.Serial()
        self.ser.port = port
        self.ser.baudrate = 115200
        self.ser.timeout = 0.2
        # DTR + RTS an: so meldet sich ein Terminal an; andere Folgen koennen den Bootloader ausloesen
        self.ser.dtr = True
        self.ser.rts = True
        self.ser.open()
        self.next_id = 1
        self.buf = b""
        self.ser.reset_input_buffer()

    def send(self, cmd, **params):
        """Sendet eine Anfrage, ohne auf die Antwort zu warten; liefert (id, cmd)."""
        msg = {"id": self.next_id, "cmd": cmd, **params}
        self.next_id += 1
        self.ser.write((json.dumps(msg, ensure_ascii=False) + "\n").encode("utf-8"))
        return msg["id"], cmd

    def wait(self, pending, timeout=5.0):
        """Wartet auf die Antwort zu einer mit send() gestellten Anfrage."""
        msg_id, cmd = pending
        deadline = time.time() + timeout
        while time.time() < deadline:
            self.buf += self.ser.read(self.ser.in_waiting or 1)
            while b"\n" in self.buf:
                raw, self.buf = self.buf.split(b"\n", 1)
                text = raw.decode("utf-8", "replace").strip()
                if not text.startswith("{"):
                    if text:
                        print("  [Geraet]", text)
                    continue
                res = json.loads(text)
                if res.get("id") != msg_id:
                    continue
                if not res.get("ok"):
                    sys.exit(f"Fehler bei {cmd}: {res.get('error')}")
                return res
        sys.exit(f"Keine Antwort auf {cmd}")

    def request(self, cmd, timeout=5.0, **params):
        return self.wait(self.send(cmd, **params), timeout)


def parse_value(text):
    if text.lower() in ("true", "false"):
        return text.lower() == "true"
    return int(text)


def main():
    args = sys.argv[1:]
    port = None
    if len(args) >= 2 and args[0] == "--port":
        port, args = args[1], args[2:]
    if not args:
        sys.exit(__doc__)
    dev = Device(port or find_port())
    cmd, rest = args[0], args[1:]

    if cmd == "info":
        print(json.dumps(dev.request("info"), indent=2, ensure_ascii=False))
    elif cmd == "settings":
        if rest:
            values = {k: parse_value(v) for k, v in (a.split("=", 1) for a in rest)}
            res = dev.request("set_settings", settings=values)
        else:
            res = dev.request("get_settings")
        print(json.dumps(res["settings"], indent=2))
    elif cmd == "macros":
        res = dev.request("get_macros")
        for i, m in enumerate(res["macros"]):
            print(f"{i}: {m['name']:<20} Symbol {m['symbol']:<12} Modifier 0x{m['mods']:02X}  Taste 0x{m['key']:02X}")
        print("Symbole:", ", ".join(res["symbols"]))
    elif cmd == "macros-set":
        with open(rest[0], encoding="utf-8") as f:
            dev.request("set_macros", macros=json.load(f))
        print("Makros gespeichert")
    elif cmd == "run":
        dev.request("run_macro", index=int(rest[0]))
    elif cmd == "gifs":
        res = dev.request("list_gifs")
        for g in res["gifs"]:
            print(f"{'an ' if g['enabled'] else 'aus'}  {g['size'] // 1024:6d} KB  {g['name']}")
        print(f"frei: {res['storage_free_kb'] / 1024:.1f} MB")
    elif cmd in ("gif-on", "gif-off"):
        dev.request("set_gif", name=rest[0], enabled=cmd == "gif-on")
    elif cmd == "delete":
        dev.request("delete", name=rest[0])
    elif cmd == "upload":
        if not os.path.isfile(rest[0]):
            sys.exit(f"Datei nicht gefunden: {rest[0]}")
        data = open(rest[0], "rb").read()
        name = os.path.basename(rest[0])
        chunk = dev.request("info")["chunk_max"]
        start = time.time()
        dev.request("upload_begin", name=name, size=len(data))
        # Immer 2 Bloecke unterwegs: das Geraet schreibt einen, waehrend der naechste schon ankommt
        # (Empfangspuffer des Geraets: 16 KB, ein Block ca. 5,5 KB)
        in_flight = []
        for offset in range(0, len(data), chunk):
            part = base64.b64encode(data[offset:offset + chunk]).decode()
            in_flight.append(dev.send("upload_chunk", data=part))
            if len(in_flight) >= 2:
                dev.wait(in_flight.pop(0))
            print(f"\r  {min(offset + chunk, len(data)) * 100 // len(data)} %", end="", flush=True)
        for pending in in_flight:
            dev.wait(pending)
        dev.request("upload_end", timeout=15)
        secs = time.time() - start
        print(f"\r{name}: {len(data) // 1024} KB in {secs:.1f} s ({len(data) / 1024 / secs:.0f} KB/s)")
    elif cmd == "download":
        out, offset, size = bytearray(), 0, None
        while size is None or offset < size:
            res = dev.request("read", name=rest[0], offset=offset)
            size = res["size"]
            part = base64.b64decode(res["data"])
            if not part:
                break
            out += part
            offset += len(part)
        open(rest[1], "wb").write(out)
        print(f"{len(out)} Bytes gespeichert")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
