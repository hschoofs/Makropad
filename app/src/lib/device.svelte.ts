// Verbindung zum Makropad als reaktiver Zustand: Protokoll (eine JSON-Nachricht pro Zeile), Ping,
// automatisches Wiederverbinden. Gilt fuer Web-App und Desktop-App; nur der Port unterscheidet sich (serial/).
import { loadBackend, type PortInfo, type SerialBackend, type SerialLink } from "./serial";

/** unsupported: Browser ohne Web Serial; searching: kein (freigegebenes) Makropad gefunden */
export type ConnState = "unsupported" | "searching" | "connecting" | "connected" | "paused";

export interface DeviceInfo {
  name: string;
  firmware: string;
  protocol: number;
  storage_total_kb: number;
  storage_free_kb: number;
  gifs: number;
  macros_max: number;
  gif_max_bytes: number;
  chunk_max: number;
  // Firmware-Update ueber die App (fehlt bei aelterer Firmware; 0 = alte Partitionstabelle)
  firmware_max_bytes?: number;
  firmware_slot?: string;
  firmware_pending?: boolean; // neue Version laeuft noch auf Probe
  firmware_rolled_back?: boolean; // eine neue Version ist abgestuerzt, die vorige laeuft wieder
  folders?: boolean; // Hintergruende und Tiere ueber die App verwalten (list, delete_dir, rescan, "dir")
}

export interface Status {
  state: ConnState;
  port: string | null;
  info: DeviceInfo | null;
  error: string | null;
}

export interface LogLine {
  id: number;
  time: string;
  text: string;
}

export interface DeviceSettings {
  brightness: number;
  brightness_min: number;
  leds: number;
  screensaver_s: number;
  screensaver_options_s: number[];
  saver_content?: "gifs" | "cat"; // fehlt bei aelterer Firmware
  sleep_s: number;
  sleep_options_s: number[];
  sleep_dim?: boolean; // Ruhezustand: Display nur dimmen (fehlt bei aelterer Firmware)
  scroll_reverse: boolean;
  // System am PC: "mac" = Mac-Kuerzel fuer Makros, Zoom und Mikro (fehlt bei Firmware vor 0.10.0)
  host_os?: "windows" | "mac";
  // Farben als Zahl 0xRRGGBB
  mode_colors: number[]; // Lautstärke, Scrollen, Zoom
  led_fixed: boolean; // LEDs immer in led_color statt in der Modusfarbe
  led_color: number;
  mute_color: number;
  macro_color: number;
  led_palette: number[]; // Farben, die am Gerät auswählbar sind
  led_flash_ms: number;
  led_flash_options_ms: number[];
  led_ambient: number; // 0 = aus, 1 = schwach, 2 = mittel, 3 = hell
  led_idle: number; // 0 = aus, 1 = gedimmt, 2 = atmen, 3 = kreisen
  // Encoder-Knopf: je Modus (Lautstärke, Scrollen, Zoom) die Aktion als Kennung, z. B. "mute" oder "macro:2"
  // (fehlt bei aelterer Firmware)
  buttons?: ButtonRow[];
  // Externe Tasten am I2C-Stecker: je Taste eine Zeile, gilt in allen Modi (fehlt bei Firmware vor 0.9.0)
  keys?: ButtonRow[];
  // Hintergrund: Datei in backgrounds/, "" = keiner (fehlt bei aelterer Firmware)
  background?: string;
  background_options?: string[];
  // Haustier: Ordner auf dem Laufwerk, "" = eingebauter Finn (fehlt bei aelterer Firmware)
  pet?: string;
  pet_options?: { id: string; name: string }[];
  // Tiere automatisch wechseln: Abstand in Sekunden, 0 = aus (fehlt bei aelterer Firmware)
  pet_swap_s?: number;
  pet_swap_options_s?: number[];
  // Pflege (nur lesend): Laune in Prozent, Text, Leckerlis
  pet_mood?: number;
  pet_mood_text?: string;
  pet_treats?: number;
  pet_treat_max?: number;
  button_actions?: { id: string; name: string }[]; // feste Aktionen; Makros kommen dazu
}

export interface ButtonRow {
  click: string;
  double: string;
  long: string;
}

export interface Macro {
  name: string;
  symbol: string;
  mods: number; // Windows-Kuerzel
  key: number;
  // Mac-Kuerzel (Win-Bit = Cmd, Alt-Bit = Option); beides 0 = Windows-Kuerzel mit Strg <-> Cmd getauscht.
  // Fehlt bei Firmware vor 0.10.0.
  mac_mods?: number;
  mac_key?: number;
}

/** Fehlercodes des Geraets bzw. der Verbindung in verstaendlichem Deutsch */
const ERRORS: Record<string, string> = {
  not_connected: "Makropad ist nicht verbunden.",
  timeout: "Das Makropad antwortet nicht.",
  write_failed: "Senden an das Makropad fehlgeschlagen.",
  closed: "Die Verbindung wurde getrennt.",
  bad_json: "Ungültige Nachricht.",
  unknown_cmd: "Die Firmware kennt diesen Befehl nicht – bitte Firmware aktualisieren.",
  bad_request: "Ungültige Anfrage.",
  storage_unavailable: "Der Speicher ist gerade nicht verfügbar (USB-Laufwerk offen?).",
  save_failed: "Speichern auf dem Makropad fehlgeschlagen.",
  macro_count: "Es sind 1 bis 8 Makros möglich.",
  macro_name: "Jedes Makro braucht einen Namen (höchstens 32 Zeichen).",
  macro_symbol: "Unbekanntes Symbol.",
  macro_key: "Ungültige Tastenkombination.",
  bad_index: "Dieses Makro gibt es nicht.",
  bad_name: "Ungültiger Dateiname.",
  bad_size: "Ungültige Dateigröße.",
  no_space: "Nicht genug Speicherplatz auf dem Makropad.",
  not_found: "Datei nicht gefunden.",
  io_error: "Fehler beim Zugriff auf den Speicher.",
  no_upload: "Keine Übertragung aktiv.",
  bad_data: "Fehlerhafte Daten empfangen.",
  incomplete: "Übertragung unvollständig.",
  // Firmware-Update
  busy: "Das Makropad startet gerade neu.",
  no_slot: "Kein Platz für ein Update – die Firmware einmal per Kabel flashen.",
  bad_image: "Die Firmware-Datei ist beschädigt oder passt nicht zu diesem Gerät.",
  not_firmware: "Das ist keine Firmware-Datei (firmware.bin).",
  not_makropad: "Das ist keine Firmware für das Makropad.",
  too_big: "Die Firmware ist zu groß für das Makropad.",
  no_ota: "Diese Firmware kann noch nicht über die App aktualisiert werden – einmal per Kabel flashen.",
  restart_timeout: "Das Makropad hat sich nach dem Neustart nicht wieder gemeldet.",
  rolled_back: "Die neue Firmware ist beim Start abgestürzt – die vorige Version läuft wieder.",
  version_mismatch: "Nach dem Neustart läuft eine andere Version als erwartet.",
  download_failed: "Die Firmware konnte nicht heruntergeladen werden (Internetverbindung?).",
  checksum: "Die heruntergeladene Firmware ist beschädigt – bitte erneut versuchen.",
  bad_dir: "Ungültiger Ordner.",
  not_empty: "Der Ordner enthält Unterordner und wird nicht gelöscht.",
};

export function errorText(error: unknown): string {
  const code = typeof error === "string" ? error : error instanceof Error ? error.message : String(error);
  return ERRORS[code] ?? `Fehler: ${code}`;
}

const MAX_LOG_LINES = 1000;
const REQUEST_TIMEOUT_MS = 5000;
const HANDSHAKE_TIMEOUT_MS = 3000;
const PING_INTERVAL_MS = 2000;
/** So viele Pings hintereinander ohne Antwort, dann gilt die Verbindung als verloren */
const MAX_MISSED_PINGS = 3;
const SCAN_INTERVAL_MS = 1500;
/** Ports, die nicht geantwortet haben, so lange nicht erneut versuchen */
const RETRY_BAD_PORT_MS = 10000;

interface PendingRequest {
  resolve(value: unknown): void;
  reject(error: Error): void;
  timer: ReturnType<typeof setTimeout>;
}

type SessionEnd = "lost" | "no_answer" | "busy" | "paused";

const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));

class DeviceStore {
  status = $state<Status>({ state: "searching", port: null, info: null, error: null });
  logs = $state<LogLine[]>([]);
  #nextLogId = 1;
  #started = false;
  #backend: SerialBackend | null = null;
  /** Web-App: Port muss einmal per Klick freigegeben werden. $state, weil die Port-Schicht erst nach dem
   *  ersten Zeichnen geladen ist (sonst erschien "Makropad auswaehlen" erst bei der naechsten Statusaenderung). */
  canChoosePort = $state(false);
  #link: SerialLink | null = null;
  #pending = new Map<number, PendingRequest>();
  #nextId = 1;
  #paused = false;
  /** Beendet die laufende Verbindung bzw. Wartezeit vorzeitig */
  #interrupt: (() => void) | null = null;

  get connected() {
    return this.status.state === "connected";
  }

  get kind() {
    return this.#backend?.kind ?? null;
  }

  async init() {
    if (this.#started) return;
    this.#started = true;
    this.#backend = await loadBackend();
    this.canChoosePort = !!this.#backend?.choosePort;
    if (!this.#backend) {
      this.#setStatus("unsupported");
      return;
    }
    this.#run();
  }

  /** Web-App: Makropad im Auswahldialog des Browsers freigeben (nur aus einem Klick heraus aufrufen) */
  async choosePort() {
    const port = await this.#backend?.choosePort?.();
    if (port) this.#wake();
    return !!port;
  }

  #setStatus(state: ConnState, port: string | null = null, info: DeviceInfo | null = null, error: string | null = null) {
    this.status = { state, port, info, error };
  }

  #log(text: string) {
    const time = new Date().toLocaleTimeString("de-DE");
    this.logs.push({ id: this.#nextLogId++, time, text });
    if (this.logs.length > MAX_LOG_LINES) this.logs.splice(0, this.logs.length - MAX_LOG_LINES);
  }

  clearLogs() {
    this.logs = [];
  }

  /** Protokollbefehl senden; wirft bei Fehlern den Fehlercode (siehe errorText) */
  request<T = Record<string, unknown>>(cmd: string, params?: Record<string, unknown>, timeoutMs?: number): Promise<T> {
    if (!this.connected) return Promise.reject(new Error("not_connected"));
    return this.#call<T>(cmd, params, timeoutMs);
  }

  /** Verbindung trennen (Port freigeben, z. B. fuer Flashen oder den seriellen Monitor) bzw. wieder suchen */
  async setPaused(paused: boolean) {
    this.#paused = paused;
    this.#wake();
  }

  /** Geraeteinfo neu abfragen (z. B. freier Speicher nach Aenderungen) */
  async refreshInfo() {
    if (!this.connected) return;
    const info = await this.request<DeviceInfo>("info");
    if (info && this.connected) this.status.info = info;
  }

  // ---------------------------------------------------------------- Verbindung

  #wake() {
    this.#interrupt?.();
  }

  /** Warten, bis die Zeit um ist oder #wake() aufgerufen wird */
  #wait(ms: number) {
    return new Promise<void>((resolve) => {
      const timer = setTimeout(done, ms);
      function done() {
        clearTimeout(timer);
        resolve();
      }
      this.#interrupt = done;
    });
  }

  async #run() {
    const badPorts = new Map<string, number>();
    for (;;) {
      if (this.#paused) {
        if (this.status.state !== "paused") this.#setStatus("paused");
        await this.#wait(60_000);
        continue;
      }
      const now = Date.now();
      for (const [id, since] of badPorts) if (now - since > RETRY_BAD_PORT_MS) badPorts.delete(id);

      let ports: PortInfo[] = [];
      try {
        ports = (await this.#backend!.ports()).filter((p) => !badPorts.has(p.id));
      } catch {
        /* naechster Versuch */
      }
      if (ports.length === 0) {
        if (this.status.state !== "searching" || this.status.error) this.#setStatus("searching");
        await this.#wait(SCAN_INTERVAL_MS);
        continue;
      }

      const end = await this.#session(ports[0]);
      if (end === "no_answer") badPorts.set(ports[0].id, Date.now());
      if (end === "busy") await this.#wait(SCAN_INTERVAL_MS);
    }
  }

  /** Eine Verbindung vom Oeffnen bis zum Ende */
  async #session(port: PortInfo): Promise<SessionEnd> {
    let closedReason: string | undefined;
    let markClosed!: () => void;
    const closed = new Promise<void>((resolve) => (markClosed = resolve));

    try {
      this.#link = await this.#backend!.open(port, {
        onLine: (line) => this.#onLine(line),
        onClose: (error) => {
          closedReason = error;
          markClosed();
        },
      });
    } catch (e) {
      this.#setStatus("searching", port.label, null, e instanceof Error ? e.message : String(e));
      return "busy";
    }

    this.#setStatus("connecting", port.label);
    let end: SessionEnd = "lost";
    let pingTimer: ReturnType<typeof setInterval> | undefined;
    try {
      // Handshake: antwortet hier ein Makropad?
      const info = await Promise.race([
        this.#call<DeviceInfo>("info", undefined, HANDSHAKE_TIMEOUT_MS),
        closed.then(() => null),
      ]).catch(() => null);
      if (!info) {
        end = closedReason ? "lost" : "no_answer";
        return end;
      }
      this.#setStatus("connected", port.label, info);

      // Ping alle 2 s: sonst gibt das Geraet nach 5 s das USB-Laufwerk wieder frei
      let missed = 0;
      let markFrozen!: () => void;
      const frozen = new Promise<void>((resolve) => (markFrozen = resolve));
      pingTimer = setInterval(() => {
        this.#call("ping").then(
          () => (missed = 0),
          () => {
            if (++missed >= MAX_MISSED_PINGS) markFrozen();
          },
        );
      }, PING_INTERVAL_MS);

      const paused = new Promise<void>((resolve) => {
        if (this.#paused) resolve(); // waehrend des Handshakes getrennt
        this.#interrupt = () => {
          if (this.#paused) resolve();
        };
      });
      await Promise.race([closed, frozen, paused]);
      end = this.#paused ? "paused" : "lost";
      return end;
    } finally {
      clearInterval(pingTimer);
      this.#interrupt = null;
      const link = this.#link;
      this.#link = null;
      for (const [, p] of this.#pending) {
        clearTimeout(p.timer);
        p.reject(new Error("not_connected"));
      }
      this.#pending.clear();
      await link?.close().catch(() => {});
      if (this.status.state === "connected") this.#log("— Verbindung getrennt —");
      this.#setStatus(this.#paused ? "paused" : "searching");
    }
  }

  /** Anfrage senden; die Antwort loest das Promise auf (ok) bzw. lehnt es mit dem Fehlercode ab */
  #call<T = Record<string, unknown>>(cmd: string, params?: Record<string, unknown>, timeoutMs = REQUEST_TIMEOUT_MS): Promise<T> {
    const link = this.#link;
    if (!link) return Promise.reject(new Error("not_connected"));
    const id = this.#nextId++;
    return new Promise<T>((resolve, reject) => {
      const timer = setTimeout(() => {
        this.#pending.delete(id);
        reject(new Error("timeout"));
      }, timeoutMs);
      this.#pending.set(id, { resolve: (v) => resolve(v as T), reject, timer });
      link.write(JSON.stringify({ ...params, id, cmd }) + "\n").catch(() => {
        clearTimeout(timer);
        this.#pending.delete(id);
        reject(new Error("write_failed"));
      });
    });
  }

  #onLine(line: string) {
    if (!line.startsWith("{")) {
      this.#log(line);
      return;
    }
    let msg: Record<string, unknown>;
    try {
      msg = JSON.parse(line);
    } catch {
      this.#log(line);
      return;
    }
    const pending = typeof msg.id === "number" ? this.#pending.get(msg.id) : undefined;
    if (!pending) return;
    this.#pending.delete(msg.id as number);
    clearTimeout(pending.timer);
    if (msg.ok === true) pending.resolve(msg);
    else pending.reject(new Error(typeof msg.error === "string" ? msg.error : "unknown"));
  }
}

export const device = new DeviceStore();
