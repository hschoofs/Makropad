// Firmware-Update ueber die App (siehe PLAN.md, "Firmware-Update ueber die App"):
// neueste Version auf GitHub Pages nachsehen (oder Datei waehlen), Datei pruefen (Pruefsumme, Kennung, Groesse),
// in Bloecken uebertragen, Neustart abwarten, neue Version pruefen.
// Der Zustand liegt hier statt in der Seite: ein laufendes Update geht beim Seitenwechsel weiter.
import { device, type DeviceInfo } from "./device.svelte";
import { toBase64 } from "./gifs";

/** Kennung im Image (src/ota.cpp): "MAKROPAD-FIRMWARE:<Version>;" */
const TAG = "MAKROPAD-FIRMWARE:";
const IMAGE_MAGIC = 0xe9;
/** Bloecke, die gleichzeitig unterwegs sind (Empfangspuffer des Geraets: 16 KB, ein Block ca. 5,5 KB) */
const IN_FLIGHT = 2;
const DEFAULT_CHUNK = 4096;
/** Das Geraet prueft am Ende das ganze Image (SHA-256) */
const END_TIMEOUT_MS = 15_000;
/** So lange auf das Trennen bzw. das Wiederverbinden nach dem Neustart warten */
const DISCONNECT_TIMEOUT_MS = 8_000;
const RECONNECT_TIMEOUT_MS = 30_000;
/** Probezeit der neuen Firmware auf dem Geraet (VALID_AFTER_MS in src/ota.cpp) plus Reserve */
const PROBATION_MS = 17_000;
/** Hier legt GitHub Actions die neueste Firmware ab (.github/workflows/pages.yml): latest.json + .bin.
 *  Absolute Adresse, damit es auch in der Desktop-App und beim Entwickeln (localhost) funktioniert. */
const UPDATE_URL = "https://hschoofs.github.io/Makropad/firmware/";
/** Neueste Version hoechstens so oft nachsehen */
const CHECK_INTERVAL_MS = 10 * 60_000;

/** firmware/latest.json */
export interface LatestFirmware {
  version: string;
  file: string;
  size: number;
  sha256: string;
}

export interface FirmwareFile {
  name: string;
  version: string;
  data: Uint8Array;
}

export type UpdatePhase = "idle" | "downloading" | "sending" | "checking" | "restarting" | "done" | "error";

const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));

/** Datei pruefen; wirft einen Fehlercode (siehe errorText in device.svelte.ts) */
export function readFirmwareFile(name: string, data: Uint8Array): FirmwareFile {
  if (data.length < 1024 || data[0] !== IMAGE_MAGIC) throw new Error("not_firmware");
  const version = findTag(data);
  if (!version) throw new Error("not_makropad");
  return { name, version, data };
}

function findTag(data: Uint8Array): string | null {
  const tag = new TextEncoder().encode(TAG);
  outer: for (let i = 0; i + tag.length < data.length; i++) {
    for (let j = 0; j < tag.length; j++) if (data[i + j] !== tag[j]) continue outer;
    const start = i + tag.length;
    const end = data.indexOf(0x3b /* ; */, start);
    if (end < 0 || end - start > 32) return null;
    return new TextDecoder().decode(data.subarray(start, end));
  }
  return null;
}

/** Versionen vergleichen ("0.7.0" < "0.10.0"): negativ, 0 oder positiv */
export function compareVersions(a: string, b: string): number {
  const pa = a.split(".").map((n) => parseInt(n, 10) || 0);
  const pb = b.split(".").map((n) => parseInt(n, 10) || 0);
  for (let i = 0; i < Math.max(pa.length, pb.length); i++) {
    const d = (pa[i] ?? 0) - (pb[i] ?? 0);
    if (d !== 0) return d;
  }
  return 0;
}

/** Kann die Firmware auf dem Geraet ueber die App aktualisiert werden? */
export function updateSupported(info: DeviceInfo | null): boolean {
  return !!info?.firmware_max_bytes;
}

class FirmwareUpdater {
  phase = $state<UpdatePhase>("idle");
  /** 0–100 waehrend "sending" */
  progress = $state(0);
  file = $state<FirmwareFile | null>(null);
  /** Fehlercode bei phase "error" */
  error = $state<string | null>(null);
  /** Version nach erfolgreichem Update */
  installed = $state<string | null>(null);

  /** Neueste veroeffentlichte Version (null = noch nicht bekannt bzw. nicht erreichbar) */
  latest = $state<LatestFirmware | null>(null);
  latestError = $state(false);
  lookingUp = $state(false);
  #lookedUpAt = 0;

  get busy() {
    return ["downloading", "sending", "checking", "restarting"].includes(this.phase);
  }

  /** Neueste Version auf GitHub Pages nachsehen (gemerkt fuer CHECK_INTERVAL_MS) */
  async lookUp(force = false) {
    if (this.lookingUp || (!force && Date.now() - this.#lookedUpAt < CHECK_INTERVAL_MS)) return;
    this.lookingUp = true;
    try {
      const response = await fetch(UPDATE_URL + "latest.json", { cache: "no-store" });
      if (!response.ok) throw new Error(String(response.status));
      const latest = (await response.json()) as LatestFirmware;
      if (typeof latest.version !== "string" || typeof latest.file !== "string") throw new Error("bad_json");
      this.latest = latest;
      this.latestError = false;
      this.#lookedUpAt = Date.now();
    } catch {
      this.latestError = true;
    } finally {
      this.lookingUp = false;
    }
  }

  /** Neueste Version herunterladen, pruefen und installieren */
  async installLatest() {
    const latest = this.latest;
    if (!latest || this.busy) return;
    this.error = null;
    this.phase = "downloading";
    try {
      const response = await fetch(UPDATE_URL + encodeURIComponent(latest.file), { cache: "no-store" });
      if (!response.ok) throw new Error("download_failed");
      const data = new Uint8Array(await response.arrayBuffer());
      if (data.length !== latest.size || (await sha256(data)) !== latest.sha256) throw new Error("checksum");
      const fw = readFirmwareFile(latest.file, data);
      if (fw.version !== latest.version) throw new Error("checksum");
      this.file = fw;
    } catch (e) {
      const code = e instanceof Error ? e.message : String(e);
      // fetch wirft bei fehlender Verbindung einen TypeError
      this.error = e instanceof TypeError ? "download_failed" : code;
      this.phase = "error";
      return;
    }
    await this.#install();
  }

  select(file: FirmwareFile | null) {
    if (this.busy) return;
    this.file = file;
    this.phase = "idle";
    this.error = null;
    this.progress = 0;
  }

  /** Ausgewaehlte Datei installieren */
  async install() {
    if (!this.file || this.busy) return;
    await this.#install();
  }

  async #install() {
    const fw = this.file;
    if (!fw) return;
    this.error = null;
    this.installed = null;
    try {
      const max = device.status.info?.firmware_max_bytes ?? 0;
      if (!max) throw new Error("no_ota");
      if (fw.data.length > max) throw new Error("too_big");

      this.phase = "sending";
      this.progress = 0;
      await send(fw.data, (sent, total) => (this.progress = Math.round((sent / total) * 100)));

      this.phase = "checking";
      await device.request("fw_end", {}, END_TIMEOUT_MS);

      this.phase = "restarting";
      const info = await waitForRestart();
      if (info.firmware !== fw.version) {
        throw new Error(info.firmware_rolled_back ? "rolled_back" : "version_mismatch");
      }
      this.installed = info.firmware;
      this.phase = "done";
      this.file = null;
      // Nach der Probezeit gilt die neue Version als gut: Anzeige auffrischen
      setTimeout(() => device.refreshInfo().catch(() => {}), PROBATION_MS);
    } catch (e) {
      this.error = e instanceof Error ? e.message : String(e);
      this.phase = "error";
      // Abgebrochene Uebertragung: das Geraet verwirft den halben Platz selbst (fw_begin/Trennen)
    }
  }
}

async function sha256(data: Uint8Array): Promise<string> {
  const digest = await crypto.subtle.digest("SHA-256", data as Uint8Array<ArrayBuffer>);
  return [...new Uint8Array(digest)].map((b) => b.toString(16).padStart(2, "0")).join("");
}

async function send(data: Uint8Array, onProgress: (sent: number, total: number) => void) {
  const total = data.length;
  const chunk = device.status.info?.chunk_max ?? DEFAULT_CHUNK;
  await device.request("fw_begin", { size: total });
  // Immer mehrere Bloecke unterwegs: das Geraet schreibt einen, waehrend der naechste ankommt
  const inFlight: { done: Promise<unknown>; length: number }[] = [];
  let confirmed = 0;
  const confirmOldest = async () => {
    const oldest = inFlight.shift()!;
    await oldest.done;
    confirmed += oldest.length;
    onProgress(confirmed, total);
  };
  for (let offset = 0; offset < total; offset += chunk) {
    const part = data.subarray(offset, offset + chunk);
    const done = device.request("fw_chunk", { data: toBase64(part) });
    done.catch(() => {}); // ausgewertet wird beim Warten (sonst "unbehandelte Ablehnung")
    inFlight.push({ done, length: part.length });
    if (inFlight.length >= IN_FLIGHT) await confirmOldest();
  }
  while (inFlight.length) await confirmOldest();
}

/** Warten, bis das Geraet neu gestartet ist und sich wieder gemeldet hat */
async function waitForRestart(): Promise<DeviceInfo> {
  const until = (ms: number, test: () => boolean) =>
    (async () => {
      const end = Date.now() + ms;
      while (Date.now() < end) {
        if (test()) return true;
        await sleep(200);
      }
      return false;
    })();
  // Das Geraet startet kurz nach der Antwort neu; die Verbindung bricht dabei ab
  if (!(await until(DISCONNECT_TIMEOUT_MS, () => !device.connected))) throw new Error("restart_timeout");
  if (!(await until(RECONNECT_TIMEOUT_MS, () => device.connected && !!device.status.info))) {
    throw new Error("restart_timeout");
  }
  return device.status.info!;
}

export const firmware = new FirmwareUpdater();
