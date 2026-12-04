// Kurze Meldungen unten rechts ("Gespeichert", Fehler ...)
export type ToastKind = "success" | "error" | "info";

export interface Toast {
  id: number;
  text: string;
  kind: ToastKind;
}

class ToastStore {
  items = $state<Toast[]>([]);
  #nextId = 1;

  show(text: string, kind: ToastKind = "info", durationMs = 3500) {
    const id = this.#nextId++;
    this.items.push({ id, text, kind });
    setTimeout(() => this.dismiss(id), durationMs);
  }

  success(text: string) {
    this.show(text, "success");
  }

  error(text: string) {
    this.show(text, "error", 6000);
  }

  dismiss(id: number) {
    this.items = this.items.filter((t) => t.id !== id);
  }
}

export const toasts = new ToastStore();
