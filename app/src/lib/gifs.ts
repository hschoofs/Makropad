// GIFs: aufbereiten (WebAssembly), hochladen und lesen (Protokoll), Vorschau-Zwischenspeicher (IndexedDB).
import { device } from "./device.svelte";
import { convertImage, type Fit } from "./gifconv";

export type { Fit } from "./gifconv";

export interface DeviceGif {
  name: string;
  size: number;
  enabled: boolean;
}

export interface PreparedGif {
  /** Vorgeschlagener Dateiname auf dem Geraet */
  name: string;
  data: Uint8Array;
  frames: number;
  duration_ms: number;
  bytes: number;
  original_bytes: number;
  reduced: boolean;
}

export const IMAGE_EXTENSIONS = ["gif", "png", "jpg", "jpeg", "webp"];
/** fuer <input type="file" accept> */
export const IMAGE_ACCEPT = IMAGE_EXTENSIONS.map((e) => `.${e}`).join(",");

/** Bloecke, die gleichzeitig unterwegs sind (Empfangspuffer des Geraets: 16 KB, ein Block ca. 5,5 KB) */
const IN_FLIGHT = 2;
const DEFAULT_CHUNK = 4096;
const END_TIMEOUT_MS = 15000;

export function isImageFile(file: File) {
  return IMAGE_EXTENSIONS.includes(file.name.split(".").pop()?.toLowerCase() ?? "");
}

/** Bilddatei fuer das Display aufbereiten */
export async function prepareGif(file: File, fit: Fit, maxBytes: number): Promise<PreparedGif> {
  const converted = await convertImage(await file.arrayBuffer(), fit, maxBytes);
  return {
    name: deviceFileName(file.name),
    data: converted.data,
    frames: converted.frames,
    duration_ms: converted.duration_ms,
    bytes: converted.data.length,
    original_bytes: file.size,
    reduced: converted.reduced,
  };
}

export function gifUrl(data: Uint8Array | Blob): string {
  const blob = data instanceof Blob ? data : new Blob([data as Uint8Array<ArrayBuffer>], { type: "image/gif" });
  return URL.createObjectURL(blob);
}

/** Datei unter 'name' auf das Geraet laden; dir: "" = Hauptordner (GIFs), "backgrounds", "pets/<Ordner>" */
export async function uploadGif(
  data: Uint8Array,
  name: string,
  onProgress?: (sent: number, total: number) => void,
  dir = "",
) {
  const total = data.length;
  const chunk = device.status.info?.chunk_max ?? DEFAULT_CHUNK;
  await device.request("upload_begin", dir ? { name, size: total, dir } : { name, size: total });

  // Immer mehrere Bloecke unterwegs: das Geraet schreibt einen, waehrend der naechste ankommt
  const inFlight: { done: Promise<unknown>; length: number }[] = [];
  let confirmed = 0;
  const confirmOldest = async () => {
    const oldest = inFlight.shift()!;
    await oldest.done;
    confirmed += oldest.length;
    onProgress?.(confirmed, total);
  };
  for (let offset = 0; offset < total; offset += chunk) {
    const part = data.subarray(offset, offset + chunk);
    const done = device.request("upload_chunk", { data: toBase64(part) });
    done.catch(() => {}); // ausgewertet wird beim Warten (sonst "unbehandelte Ablehnung")
    inFlight.push({ done, length: part.length });
    if (inFlight.length >= IN_FLIGHT) await confirmOldest();
  }
  while (inFlight.length) await confirmOldest();
  await device.request("upload_end", {}, END_TIMEOUT_MS);
  if (name.toLowerCase().endsWith(".gif")) await rememberPreview({ name, size: total, dir }, data);
}

/** Datei vom Geraet lesen (dir wie bei uploadGif) */
export async function readGif(name: string, dir = ""): Promise<Uint8Array> {
  type ReadResponse = { size: number; data: string };
  const where = dir ? { name, dir } : { name };
  const first = await device.request<ReadResponse>("read", { ...where, offset: 0 });
  const size = first.size;
  const out = new Uint8Array(size);
  const head = fromBase64(first.data);
  out.set(head.subarray(0, size));
  let received = Math.min(head.length, size);
  const step = Math.max(head.length, 1);

  const offsets: number[] = [];
  for (let o = received; o < size; o += step) offsets.push(o);
  const inFlight: { offset: number; done: Promise<ReadResponse> }[] = [];
  while (offsets.length || inFlight.length) {
    while (inFlight.length < IN_FLIGHT + 1 && offsets.length) {
      const offset = offsets.shift()!;
      const done = device.request<ReadResponse>("read", { ...where, offset });
      done.catch(() => {});
      inFlight.push({ offset, done });
    }
    const { offset, done } = inFlight.shift()!;
    const part = fromBase64((await done).data);
    if (part.length === 0) break;
    out.set(part.subarray(0, size - offset), offset);
    received += part.length;
  }
  if (received < size) throw new Error("incomplete");
  return out;
}

// ---------- Vorschauen der GIFs auf dem Geraet ----------
// Zuerst aus dem Speicher, dann aus IndexedDB (bleibt ueber Neustarts erhalten), sonst einzeln nacheinander
// vom Geraet gelesen. Schluessel: Ordner + Name (ohne Gross-/Kleinschreibung, wie FAT) + Groesse.
// Gilt auch fuer Hintergruende und Tier-Bilder (dir gesetzt, Schluessel mit "/").
const previewUrls = new Map<string, string>();
let queue: Promise<unknown> = Promise.resolve();

export interface PreviewFile {
  name: string;
  size: number;
  dir?: string;
}

function cacheKey(gif: PreviewFile) {
  const path = gif.dir ? `${gif.dir}/${gif.name}` : gif.name;
  return `${path.toLowerCase()}|${gif.size}`;
}

export function cachedPreview(gif: PreviewFile): string | undefined {
  return previewUrls.get(cacheKey(gif));
}

/** Vorschau eines frisch hochgeladenen GIFs uebernehmen (spart das erneute Lesen) */
export async function rememberPreview(gif: PreviewFile, data: Uint8Array) {
  const blob = new Blob([data as Uint8Array<ArrayBuffer>], { type: "image/gif" });
  previewUrls.set(cacheKey(gif), gifUrl(blob));
  await idbPut(cacheKey(gif), blob).catch(() => {});
}

export async function loadPreview(gif: PreviewFile): Promise<string> {
  const key = cacheKey(gif);
  const known = previewUrls.get(key);
  if (known) return known;
  const stored = await idbGet(key).catch(() => undefined);
  if (stored) {
    const url = gifUrl(stored);
    previewUrls.set(key, url);
    return url;
  }
  const job = queue.then(async () => {
    const again = previewUrls.get(key);
    if (again) return again;
    const data = await readGif(gif.name, gif.dir);
    await rememberPreview(gif, data);
    return previewUrls.get(key)!;
  });
  queue = job.catch(() => {});
  return job;
}

/** Zwischenspeicher auf das beschraenken, was auf dem Geraet liegt.
 *  dir: nur Eintraege dieses Ordners pruefen ("" = Hauptordner; "pets" = alle Tier-Ordner) */
export async function prunePreviewCache(files: PreviewFile[], dir = "") {
  const keep = new Set(files.map(cacheKey));
  for (const key of await idbKeys()) {
    const path = key.slice(0, key.lastIndexOf("|"));
    const inDir = dir ? path.startsWith(dir.toLowerCase() + "/") : !path.includes("/");
    if (inDir && !keep.has(key)) await idbDelete(key);
  }
}

// ---------- IndexedDB ----------
const DB_NAME = "makropad";
const STORE = "gif-previews";
let dbPromise: Promise<IDBDatabase> | null = null;

function db(): Promise<IDBDatabase> {
  dbPromise ??= new Promise((resolve, reject) => {
    const req = indexedDB.open(DB_NAME, 1);
    req.onupgradeneeded = () => req.result.createObjectStore(STORE);
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => {
      dbPromise = null;
      reject(req.error);
    };
  });
  return dbPromise;
}

async function idbRequest<T>(mode: IDBTransactionMode, run: (store: IDBObjectStore) => IDBRequest<T>): Promise<T> {
  const store = (await db()).transaction(STORE, mode).objectStore(STORE);
  return new Promise((resolve, reject) => {
    const req = run(store);
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error);
  });
}

const idbGet = (key: string) => idbRequest<Blob | undefined>("readonly", (s) => s.get(key));
const idbPut = (key: string, blob: Blob) => idbRequest("readwrite", (s) => s.put(blob, key));
const idbDelete = (key: string) => idbRequest("readwrite", (s) => s.delete(key));
const idbKeys = async () => (await idbRequest("readonly", (s) => s.getAllKeys())).map(String);

// ---------- Hilfen ----------
export function toBase64(bytes: Uint8Array): string {
  let binary = "";
  for (let i = 0; i < bytes.length; i += 0x8000) {
    binary += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
  }
  return btoa(binary);
}

function fromBase64(text: string): Uint8Array {
  const binary = atob(text);
  const bytes = new Uint8Array(binary.length);
  for (let i = 0; i < binary.length; i++) bytes[i] = binary.charCodeAt(i);
  return bytes;
}

/** Dateiname fuer das Geraet: gueltige Zeichen, hoechstens 64 Bytes, Endung .gif */
export function deviceFileName(original: string): string {
  const dot = original.lastIndexOf(".");
  const stem = dot > 0 ? original.slice(0, dot) : original;
  let clean = stem.replace(/[/\\:*?"<>|\u0000-\u001f]/g, "_").trim().replace(/^\.+/, "");
  const encoder = new TextEncoder();
  while (encoder.encode(clean).length > 56) clean = Array.from(clean).slice(0, -1).join("");
  return `${clean || "bild"}.gif`;
}

export function formatBytes(bytes: number): string {
  if (bytes < 1024 * 1024) return `${Math.max(1, Math.round(bytes / 1024))} KB`;
  return `${(bytes / 1024 / 1024).toLocaleString("de-DE", { maximumFractionDigits: 1 })} MB`;
}

export function formatDuration(ms: number): string {
  return `${(ms / 1000).toLocaleString("de-DE", { maximumFractionDigits: 1 })} s`;
}

/** Fehlertext fuer einen Dateinamen auf dem Geraet, leer = in Ordnung (wie gifs::validName in der Firmware) */
export function nameError(name: string): string {
  const bytes = new TextEncoder().encode(name).length;
  if (!name.toLowerCase().endsWith(".gif")) return "Der Name muss auf .gif enden.";
  if (bytes < 5) return "Der Name ist zu kurz.";
  if (bytes > 64) return "Der Name ist zu lang.";
  if (/[/\\:*?"<>|]/.test(name)) return 'Nicht erlaubt: / \\ : * ? " < > |';
  if (name.startsWith(".")) return "Der Name darf nicht mit einem Punkt beginnen.";
  return "";
}
