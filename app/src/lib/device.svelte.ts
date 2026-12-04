// Verbindung zum Makropad (ueber den Rust-Teil der App) als reaktiver Zustand.
import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";

export type ConnState = "searching" | "connecting" | "connected" | "paused";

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
}

export interface Status {
  state: ConnState;
  port: string | null;
  info: (DeviceInfo & { id: number; ok: boolean }) | null;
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
  sleep_s: number;
  sleep_options_s: number[];
  scroll_reverse: boolean;
}

export interface Macro {
  name: string;
  symbol: string;
  mods: number;
  key: number;
}

/** Fehlercodes des Geraets bzw. der Verbindung in verstaendlichem Deutsch */
const ERRORS: Record<string, string> = {
  not_connected: "Makropad ist nicht verbunden.",
  timeout: "Das Makropad antwortet nicht.",
  write_failed: "Senden an das Makropad fehlgeschlagen.",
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
};

export function errorText(error: unknown): string {
  const code = typeof error === "string" ? error : error instanceof Error ? error.message : String(error);
  return ERRORS[code] ?? `Fehler: ${code}`;
}

const MAX_LOG_LINES = 1000;

class DeviceStore {
  status = $state<Status>({ state: "searching", port: null, info: null, error: null });
  logs = $state<LogLine[]>([]);
  #nextLogId = 1;
  #started = false;

  get connected() {
    return this.status.state === "connected";
  }

  async init() {
    if (this.#started) return;
    this.#started = true;
    await listen<Status>("device-status", (e) => {
      this.status = e.payload;
    });
    await listen<string>("device-log", (e) => this.#log(e.payload));
    this.status = await invoke<Status>("device_status");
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
    return invoke<T>("device_request", { cmd, params: params ?? null, timeoutMs: timeoutMs ?? null });
  }

  setPaused(paused: boolean) {
    return invoke("device_set_paused", { paused });
  }

  /** Geraeteinfo neu abfragen (z. B. freier Speicher nach Aenderungen) */
  async refreshInfo() {
    if (!this.connected) return;
    const info = await this.request<Status["info"]>("info");
    if (info) this.status.info = info;
  }
}

export const device = new DeviceStore();
