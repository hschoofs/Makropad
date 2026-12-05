// Bilder fuer das 240x240-Display aufbereiten (Rust-Code aus app/gifconv als WebAssembly in einem Worker).
import type { ConvertRequest, ConvertResponse } from "./worker";

export type Fit = "cover" | "contain";

export interface Converted {
  data: Uint8Array;
  frames: number;
  duration_ms: number;
  /** Bilder wurden weggelassen, um die Groessengrenze einzuhalten */
  reduced: boolean;
}

let worker: Worker | null = null;
let nextId = 1;
const pending = new Map<number, { resolve(c: Converted): void; reject(e: Error): void }>();

function getWorker() {
  if (!worker) {
    worker = new Worker(new URL("./worker.ts", import.meta.url), { type: "module" });
    worker.onmessage = (e: MessageEvent<ConvertResponse>) => {
      const res = e.data;
      const job = pending.get(res.id);
      pending.delete(res.id);
      if (!job) return;
      if (res.ok) {
        job.resolve({ data: new Uint8Array(res.data), frames: res.frames, duration_ms: res.duration_ms, reduced: res.reduced });
      } else {
        job.reject(new Error(res.error));
      }
    };
    worker.onerror = (e) => {
      for (const job of pending.values()) job.reject(new Error(`Umwandlung fehlgeschlagen: ${e.message}`));
      pending.clear();
      worker?.terminate();
      worker = null;
    };
  }
  return worker;
}

/** Bilddatei (GIF, PNG, JPG, WebP) umwandeln; wirft einen deutschen Fehlertext */
export function convertImage(data: ArrayBuffer, fit: Fit, maxBytes: number): Promise<Converted> {
  const id = nextId++;
  return new Promise((resolve, reject) => {
    pending.set(id, { resolve, reject });
    const request: ConvertRequest = { id, data, fit, maxBytes };
    getWorker().postMessage(request, [data]);
  });
}
