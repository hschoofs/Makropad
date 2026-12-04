// GIF-Befehle des Rust-Teils (Aufbereiten, Hochladen, Lesen) und ein Vorschau-Zwischenspeicher
import { invoke } from "@tauri-apps/api/core";
import { listen, type UnlistenFn } from "@tauri-apps/api/event";

export type Fit = "cover" | "contain";

export interface DeviceGif {
  name: string;
  size: number;
  enabled: boolean;
}

export interface PreparedGif {
  id: number;
  name: string;
  frames: number;
  duration_ms: number;
  bytes: number;
  original_bytes: number;
  reduced: boolean;
}

export interface UploadProgress {
  id: number;
  sent: number;
  total: number;
}

export const IMAGE_EXTENSIONS = ["gif", "png", "jpg", "jpeg", "webp"];

export function prepareGif(path: string, fit: Fit, maxBytes: number) {
  return invoke<PreparedGif>("gif_prepare", { path, fit, maxBytes });
}

/** Aufbereitete Daten als Blob-URL fuer <img> */
export async function preparedUrl(id: number): Promise<string> {
  const data = await invoke<ArrayBuffer>("gif_prepared_data", { id });
  return URL.createObjectURL(new Blob([data], { type: "image/gif" }));
}

export function discardGif(id: number) {
  return invoke("gif_discard", { id });
}

export function uploadGif(id: number, name: string) {
  return invoke("gif_upload", { id, name });
}

export function onUploadProgress(handler: (p: UploadProgress) => void): Promise<UnlistenFn> {
  return listen<UploadProgress>("gif-upload-progress", (e) => handler(e.payload));
}

// ---------- Vorschauen der GIFs auf dem Geraet ----------
// Zuerst aus dem Zwischenspeicher auf der Festplatte (bleibt ueber Neustarts erhalten), sonst
// einzeln nacheinander vom Geraet gelesen. Schluessel: Name + Groesse.
const previewCache = new Map<string, string>();

/** Zwischenspeicher auf das beschraenken, was auf dem Geraet liegt */
export function prunePreviewCache(gifs: { name: string; size: number }[]) {
  return invoke("gif_cache_prune", { keep: gifs.map(({ name, size }) => ({ name, size })) });
}

async function diskPreview(gif: { name: string; size: number }): Promise<string | undefined> {
  const data = await invoke<ArrayBuffer>("gif_cached", { name: gif.name, size: gif.size });
  if (data.byteLength === 0) return undefined;
  const url = URL.createObjectURL(new Blob([data], { type: "image/gif" }));
  previewCache.set(cacheKey(gif), url);
  return url;
}
let queue: Promise<unknown> = Promise.resolve();

function cacheKey(gif: { name: string; size: number }) {
  return `${gif.name.toLowerCase()}|${gif.size}`;
}

export function cachedPreview(gif: { name: string; size: number }): string | undefined {
  return previewCache.get(cacheKey(gif));
}

/** Vorschau eines frisch hochgeladenen GIFs direkt uebernehmen (spart das erneute Lesen) */
export function rememberPreview(gif: { name: string; size: number }, url: string) {
  previewCache.set(cacheKey(gif), url);
}

export async function loadPreview(gif: { name: string; size: number }): Promise<string> {
  const cached = cachedPreview(gif) ?? (await diskPreview(gif).catch(() => undefined));
  if (cached) return cached;
  const job = queue.then(async () => {
    const again = cachedPreview(gif);
    if (again) return again;
    const data = await invoke<ArrayBuffer>("gif_read", { name: gif.name });
    const url = URL.createObjectURL(new Blob([data], { type: "image/gif" }));
    previewCache.set(cacheKey(gif), url);
    return url;
  });
  queue = job.catch(() => {});
  return job;
}

// ---------- Hilfen ----------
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
