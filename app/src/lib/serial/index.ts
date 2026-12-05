import type { SerialBackend } from "./types";
import { webBackend } from "./web";

export type { LinkHandlers, PortInfo, SerialBackend, SerialLink } from "./types";

/** Laeuft die Oberflaeche in der Desktop-App? */
export const isDesktop = typeof window !== "undefined" && "__TAURI_INTERNALS__" in window;

/** Passende Port-Schicht; null = Browser ohne Web Serial (Firefox, Safari) */
export async function loadBackend(): Promise<SerialBackend | null> {
  if (isDesktop) {
    const { tauriBackend } = await import("./tauri");
    return tauriBackend();
  }
  return webBackend();
}
