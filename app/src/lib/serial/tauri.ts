// Ports in der Desktop-App: der Rust-Teil (src-tauri/src/serial.rs) oeffnet den Port und reicht Zeilen durch.
import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";
import type { LinkHandlers, PortInfo, SerialBackend, SerialLink } from "./types";

const links = new Map<number, LinkHandlers>();
let nextHandle = 1;
let listening: Promise<void> | null = null;

function startListening() {
  listening ??= (async () => {
    await listen<{ handle: number; line: string }>("serial-line", (e) => {
      links.get(e.payload.handle)?.onLine(e.payload.line);
    });
    await listen<{ handle: number; error: string | null }>("serial-closed", (e) => {
      const handlers = links.get(e.payload.handle);
      links.delete(e.payload.handle);
      handlers?.onClose(e.payload.error ?? undefined);
    });
  })();
  return listening;
}

export function tauriBackend(): SerialBackend {
  return {
    kind: "tauri",

    ports() {
      return invoke<PortInfo[]>("serial_ports");
    },

    async open(port: PortInfo, handlers: LinkHandlers): Promise<SerialLink> {
      await startListening();
      // Kennung vor dem Oeffnen vergeben, damit keine Zeile verloren geht
      const handle = nextHandle++;
      links.set(handle, handlers);
      try {
        await invoke("serial_open", { handle, name: port.id });
      } catch (e) {
        links.delete(handle);
        throw new Error(String(e));
      }
      return {
        async write(text: string) {
          await invoke("serial_write", { handle, text });
        },
        async close() {
          await invoke("serial_close", { handle });
        },
      };
    },
  };
}
