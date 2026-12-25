// Tasten fuer Makros: HID-Usage-IDs (Keyboard Page) mit Beschriftung einer deutschen Tastatur.
// HID-Codes bezeichnen die physische Taste; KeyboardEvent.code ebenfalls - darum passt die Aufnahme
// unabhaengig vom eingestellten Tastaturlayout.

export const MOD_CTRL = 0x01;
export const MOD_SHIFT = 0x02;
export const MOD_ALT = 0x04;
export const MOD_WIN = 0x08;
// rechte Modifier (Bits 4..7) - werden angezeigt, aber nicht einzeln angeboten
export const MOD_RIGHT_CTRL = 0x10;
export const MOD_RIGHT_SHIFT = 0x20;
export const MOD_RIGHT_ALT = 0x40;
export const MOD_RIGHT_WIN = 0x80;

export interface KeyDef {
  usage: number;
  code: string; // KeyboardEvent.code
  label: string;
  group: string;
}

const keys: KeyDef[] = [];
function add(group: string, usage: number, code: string, label: string) {
  keys.push({ usage, code, label, group });
}

// Buchstaben: KeyY/KeyZ sind auf deutschen Tastaturen vertauscht beschriftet
const letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
for (let i = 0; i < 26; i++) {
  const physical = letters[i];
  const label = physical === "Y" ? "Z" : physical === "Z" ? "Y" : physical;
  add("Buchstaben", 0x04 + i, `Key${physical}`, label);
}
const digits = "1234567890";
for (let i = 0; i < 10; i++) add("Ziffern", 0x1e + i, `Digit${digits[i]}`, digits[i]);

add("Sondertasten", 0x28, "Enter", "Eingabe");
add("Sondertasten", 0x29, "Escape", "Esc");
add("Sondertasten", 0x2a, "Backspace", "Rücktaste");
add("Sondertasten", 0x2b, "Tab", "Tab");
add("Sondertasten", 0x2c, "Space", "Leertaste");
add("Sondertasten", 0x39, "CapsLock", "Feststelltaste");
add("Sondertasten", 0x46, "PrintScreen", "Druck");
add("Sondertasten", 0x47, "ScrollLock", "Rollen");
add("Sondertasten", 0x48, "Pause", "Pause");
add("Sondertasten", 0x65, "ContextMenu", "Menü");

add("Zeichen", 0x2d, "Minus", "ß");
add("Zeichen", 0x2e, "Equal", "´");
add("Zeichen", 0x2f, "BracketLeft", "Ü");
add("Zeichen", 0x30, "BracketRight", "+");
add("Zeichen", 0x32, "Backslash", "#");
add("Zeichen", 0x33, "Semicolon", "Ö");
add("Zeichen", 0x34, "Quote", "Ä");
add("Zeichen", 0x35, "Backquote", "^");
add("Zeichen", 0x36, "Comma", ",");
add("Zeichen", 0x37, "Period", ".");
add("Zeichen", 0x38, "Slash", "-");
add("Zeichen", 0x64, "IntlBackslash", "<");

add("Navigation", 0x49, "Insert", "Einfg");
add("Navigation", 0x4a, "Home", "Pos1");
add("Navigation", 0x4b, "PageUp", "Bild ↑");
add("Navigation", 0x4c, "Delete", "Entf");
add("Navigation", 0x4d, "End", "Ende");
add("Navigation", 0x4e, "PageDown", "Bild ↓");
add("Navigation", 0x4f, "ArrowRight", "→");
add("Navigation", 0x50, "ArrowLeft", "←");
add("Navigation", 0x51, "ArrowDown", "↓");
add("Navigation", 0x52, "ArrowUp", "↑");

for (let i = 1; i <= 12; i++) add("Funktionstasten", 0x39 + i, `F${i}`, `F${i}`);
for (let i = 13; i <= 24; i++) add("Funktionstasten", 0x68 + (i - 13), `F${i}`, `F${i}`);

add("Ziffernblock", 0x53, "NumLock", "Num");
add("Ziffernblock", 0x54, "NumpadDivide", "Num /");
add("Ziffernblock", 0x55, "NumpadMultiply", "Num *");
add("Ziffernblock", 0x56, "NumpadSubtract", "Num -");
add("Ziffernblock", 0x57, "NumpadAdd", "Num +");
add("Ziffernblock", 0x58, "NumpadEnter", "Num Eingabe");
for (let i = 1; i <= 9; i++) add("Ziffernblock", 0x58 + i, `Numpad${i}`, `Num ${i}`);
add("Ziffernblock", 0x62, "Numpad0", "Num 0");
add("Ziffernblock", 0x63, "NumpadDecimal", "Num ,");

export const KEYS: readonly KeyDef[] = keys;
export const KEY_GROUPS = [...new Set(keys.map((k) => k.group))];

const byUsage = new Map(keys.map((k) => [k.usage, k]));
const byCode = new Map(keys.map((k) => [k.code, k]));

export function keyByCode(code: string): KeyDef | undefined {
  return byCode.get(code);
}

export function keyLabel(usage: number): string {
  if (usage === 0) return "";
  return byUsage.get(usage)?.label ?? `Taste 0x${usage.toString(16).toUpperCase().padStart(2, "0")}`;
}

/** Modifier-Codes von KeyboardEvent.code -> Bit */
const MOD_CODES: Record<string, number> = {
  ControlLeft: MOD_CTRL,
  ShiftLeft: MOD_SHIFT,
  AltLeft: MOD_ALT,
  MetaLeft: MOD_WIN,
  ControlRight: MOD_RIGHT_CTRL,
  ShiftRight: MOD_RIGHT_SHIFT,
  AltRight: MOD_RIGHT_ALT,
  MetaRight: MOD_RIGHT_WIN,
};

export function modifierBit(code: string): number {
  return MOD_CODES[code] ?? 0;
}

/** Namen der Modifier; mac: Mac-Namen in Apples Reihenfolge (Win-Bit = Cmd, Alt-Bit = Option) */
export function modifierNames(mods: number, mac = false): string[] {
  const names: string[] = [];
  if (mac) {
    if (mods & (MOD_CTRL | MOD_RIGHT_CTRL)) names.push("Ctrl");
    if (mods & (MOD_ALT | MOD_RIGHT_ALT)) names.push("Option");
    if (mods & (MOD_SHIFT | MOD_RIGHT_SHIFT)) names.push("Umschalt");
    if (mods & (MOD_WIN | MOD_RIGHT_WIN)) names.push("Cmd");
    return names;
  }
  if (mods & (MOD_CTRL | MOD_RIGHT_CTRL)) names.push("Strg");
  if (mods & (MOD_SHIFT | MOD_RIGHT_SHIFT)) names.push("Umschalt");
  if (mods & MOD_ALT) names.push("Alt");
  if (mods & MOD_RIGHT_ALT) names.push("AltGr");
  if (mods & (MOD_WIN | MOD_RIGHT_WIN)) names.push("Win");
  return names;
}

/** Tastenkombination als Liste von Tastennamen, z. B. ["Win", "Umschalt", "S"] */
export function comboParts(mods: number, key: number, mac = false): string[] {
  const parts = modifierNames(mods, mac);
  if (key) parts.push(keyLabel(key));
  return parts;
}

/** Strg und Win/Cmd tauschen (links und rechts): so macht das Geraet aus einem Windows- ein Mac-Kuerzel */
export function swapCtrlCmd(mods: number): number {
  const ctrl = mods & (MOD_CTRL | MOD_RIGHT_CTRL);
  const gui = mods & (MOD_WIN | MOD_RIGHT_WIN);
  return (mods & ~0x99) | (ctrl << 3) | (gui >> 3);
}

/** Kuerzel, das auf dem Mac gesendet wird: eigenes Mac-Kuerzel oder (beides 0) das getauschte Windows-Kuerzel */
export function macCombo(m: { mods: number; key: number; mac_mods?: number; mac_key?: number }) {
  if (m.mac_mods || m.mac_key) return { mods: m.mac_mods ?? 0, key: m.mac_key ?? 0 };
  return { mods: swapCtrlCmd(m.mods), key: m.key };
}

/** true, wenn die App gerade auf einem Mac laeuft */
export function runningOnMac(): boolean {
  if (typeof navigator === "undefined") return false;
  const data = (navigator as Navigator & { userAgentData?: { platform?: string } }).userAgentData;
  return /mac/i.test(data?.platform || navigator.platform || navigator.userAgent);
}
