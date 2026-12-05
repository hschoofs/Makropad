// Ports im Browser ueber die Web Serial API (Chrome, Edge). Der Nutzer gibt einen Port einmal frei,
// danach liefert getPorts() ihn ohne Rueckfrage (auch nach einem Neustart des Browsers).
import { BAUD_RATE, ESPRESSIF_VID, type LinkHandlers, type PortInfo, type SerialBackend, type SerialLink } from "./types";

export function webBackend(): SerialBackend | null {
  const serial = navigator.serial;
  if (!serial) return null;

  // SerialPort-Objekte haben keine Kennung: selbst vergeben
  const ids = new WeakMap<SerialPort, string>();
  const ports = new Map<string, SerialPort>();
  let nextId = 1;

  function describe(port: SerialPort): PortInfo {
    let id = ids.get(port);
    if (!id) {
      id = `web-${nextId++}`;
      ids.set(port, id);
      ports.set(id, port);
    }
    return { id, label: "USB" };
  }

  return {
    kind: "web",

    async ports() {
      const granted = await serial.getPorts();
      return granted.filter((p) => p.getInfo().usbVendorId === ESPRESSIF_VID).map(describe);
    },

    async choosePort() {
      try {
        return describe(await serial.requestPort({ filters: [{ usbVendorId: ESPRESSIF_VID }] }));
      } catch {
        return null; // abgebrochen
      }
    },

    async open(info: PortInfo, handlers: LinkHandlers): Promise<SerialLink> {
      const port = ports.get(info.id);
      if (!port) throw new Error("Port nicht mehr vorhanden.");
      try {
        await port.open({ baudRate: BAUD_RATE, bufferSize: 64 * 1024 });
      } catch (e) {
        throw new Error(
          `Der Port ist belegt (${e instanceof Error ? e.message : e}). Ist das Makropad in einem anderen Tab, ` +
            "in der Desktop-App oder im seriellen Monitor geöffnet?",
        );
      }
      return openLink(port, handlers);
    },
  };
}

async function openLink(port: SerialPort, handlers: LinkHandlers): Promise<SerialLink> {
  // DTR und RTS einzeln setzen, DTR zuerst: eine bestimmte DTR/RTS-Folge startet den Bootloader
  await port.setSignals({ dataTerminalReady: true });
  await port.setSignals({ requestToSend: true });

  const reader = port.readable!.getReader();
  const writer = port.writable!.getWriter();
  const encoder = new TextEncoder();
  let closing = false;
  let writeChain: Promise<unknown> = Promise.resolve();

  // Lesen bis zum Ende; danach Port aufraeumen und melden
  (async () => {
    const decoder = new TextDecoder();
    let buffer = "";
    let error: string | undefined;
    try {
      for (;;) {
        const { value, done } = await reader.read();
        if (done) break;
        buffer += decoder.decode(value, { stream: true });
        let end: number;
        while ((end = buffer.indexOf("\n")) >= 0) {
          const line = buffer.slice(0, end).trim();
          buffer = buffer.slice(end + 1);
          if (line) handlers.onLine(line);
        }
      }
    } catch (e) {
      error = e instanceof Error ? e.message : String(e); // z. B. Geraet abgesteckt
    }
    reader.releaseLock();
    await writeChain.catch(() => {});
    writer.releaseLock();
    try {
      // DTR vor RTS abschalten: die umgekehrte Folge gehoert zur Bootloader-Sequenz
      await port.setSignals({ dataTerminalReady: false });
      await port.setSignals({ requestToSend: false });
    } catch {
      /* Geraet schon weg */
    }
    await port.close().catch(() => {});
    handlers.onClose(closing ? undefined : (error ?? "Verbindung beendet"));
  })();

  return {
    write(text: string) {
      const job = writeChain.then(() => writer.write(encoder.encode(text)));
      writeChain = job.catch(() => {});
      return job;
    },
    async close() {
      if (closing) return;
      closing = true;
      await reader.cancel().catch(() => {});
    },
  };
}
