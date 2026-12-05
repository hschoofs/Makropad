// Web Worker: wandelt Bilder mit dem Rust-Code aus app/gifconv (WebAssembly) um, ohne die Oberflaeche zu blockieren.
import wasmUrl from "./gifconv.wasm?url";

interface Exports {
  memory: WebAssembly.Memory;
  gc_alloc(len: number): number;
  gc_free(ptr: number, len: number): void;
  gc_convert(ptr: number, len: number, fit: number, maxBytes: number): number;
  gc_result_ptr(): number;
  gc_result_len(): number;
  gc_result_frames(): number;
  gc_result_duration_ms(): number;
  gc_result_reduced(): number;
  gc_error_ptr(): number;
  gc_error_len(): number;
  gc_clear(): void;
}

export interface ConvertRequest {
  id: number;
  data: ArrayBuffer;
  fit: "cover" | "contain";
  maxBytes: number;
}

export type ConvertResponse =
  | { id: number; ok: true; data: ArrayBuffer; frames: number; duration_ms: number; reduced: boolean }
  | { id: number; ok: false; error: string };

let instance: Promise<Exports> | null = null;

function load(): Promise<Exports> {
  instance ??= fetch(wasmUrl)
    .then((r) => r.arrayBuffer())
    .then((bytes) => WebAssembly.instantiate(bytes, {}))
    .then((r) => r.instance.exports as unknown as Exports);
  return instance;
}

async function convert({ id, data, fit, maxBytes }: ConvertRequest): Promise<ConvertResponse> {
  const w = await load();
  const input = new Uint8Array(data);
  const ptr = w.gc_alloc(input.length);
  new Uint8Array(w.memory.buffer, ptr, input.length).set(input);
  const ok = w.gc_convert(ptr, input.length, fit === "contain" ? 1 : 0, maxBytes);
  w.gc_free(ptr, input.length);
  try {
    if (!ok) {
      const error = new TextDecoder().decode(new Uint8Array(w.memory.buffer, w.gc_error_ptr(), w.gc_error_len()));
      return { id, ok: false, error };
    }
    // Kopie: der WebAssembly-Speicher wird bei der naechsten Umwandlung wiederverwendet
    const out = new Uint8Array(w.memory.buffer, w.gc_result_ptr(), w.gc_result_len()).slice();
    return {
      id,
      ok: true,
      data: out.buffer,
      frames: w.gc_result_frames(),
      duration_ms: w.gc_result_duration_ms(),
      reduced: w.gc_result_reduced() !== 0,
    };
  } finally {
    w.gc_clear();
  }
}

self.onmessage = async (e: MessageEvent<ConvertRequest>) => {
  let response: ConvertResponse;
  try {
    response = await convert(e.data);
  } catch (err) {
    // Absturz im WebAssembly-Teil (z. B. Speicher voll): beim naechsten Mal frisch laden
    instance = null;
    response = { id: e.data.id, ok: false, error: `Umwandlung fehlgeschlagen: ${err}` };
  }
  const transfer = response.ok ? [response.data] : [];
  (self as unknown as Worker).postMessage(response, transfer);
};
