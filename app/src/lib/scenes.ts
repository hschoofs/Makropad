// Hintergruende und Tiere auf dem Geraet: auflisten, pruefen, hochladen, loeschen.
// Aufbau wie in der Firmware (include/background.h, include/pets.h, assets/pets/README.md).
import { device } from "./device.svelte";
import { deviceFileName, readGif, uploadGif, type PreviewFile } from "./gifs";

export const BACKGROUND_DIR = "backgrounds";
export const PET_DIR = "pets";
/** Kantenlaenge eines Hintergrunds bzw. Tier-Bilds (logische Pixel; auf dem Display 3-fach) */
export const BACKGROUND_SIZE = 80;
export const PET_SIZE = 64;
/** Tier ohne Angabe im Hintergrund: linke obere Ecke */
export const PET_DEFAULT_POS = 8;
const BACKGROUND_MAX_BYTES = 1024 * 1024;
const PET_GIF_MAX_BYTES = 512 * 1024;
/** Diese Animationen braucht jedes Tier (pets::REQUIRED_COUNT) */
export const REQUIRED_ANIMS = ["idle", "happy", "annoyed", "look", "mute", "hop", "petted", "lie_down", "sleep"];

interface ListEntry {
  name: string;
  size: number;
  dir: boolean;
}

async function list(dir: string): Promise<ListEntry[]> {
  const res = await device.request<{ files: ListEntry[] }>("list", { dir });
  return res.files;
}

const isGifName = (name: string) => /\.gif$/i.test(name) && !name.startsWith("._");
const byName = (a: { name: string }, b: { name: string }) => a.name.localeCompare(b.name, "de");

/** Kann die Firmware Hintergruende und Tiere ueber die App verwalten? */
export function foldersSupported(): boolean {
  return !!device.status.info?.folders;
}

/** Nach Uploads: Hintergruende und Tiere auf dem Geraet neu einlesen */
export async function rescan() {
  await device.request("rescan");
}

// ---------------------------------------------------------------- Hintergruende

export interface DeviceBackground extends PreviewFile {
  dir: typeof BACKGROUND_DIR;
}

export async function listBackgrounds(): Promise<DeviceBackground[]> {
  return (await list(BACKGROUND_DIR))
    .filter((f) => !f.dir && isGifName(f.name))
    .map((f) => ({ name: f.name, size: f.size, dir: BACKGROUND_DIR as typeof BACKGROUND_DIR }))
    .sort(byName);
}

export async function deleteBackground(name: string) {
  await device.request("delete", { dir: BACKGROUND_DIR, name });
}

/** Aussehen aus dem GIF-Kommentar ("finn_x=12 finn_y=8 shadow=40 tint=6080C0,15") */
export interface BackgroundMeta {
  petX: number;
  petY: number;
}

export function backgroundMeta(data: Uint8Array): BackgroundMeta {
  const comment = gifComments(data);
  const value = (key: string) => {
    const m = comment.match(new RegExp(`${key}=(\\d+)`));
    return m ? Math.min(16, parseInt(m[1], 10)) : PET_DEFAULT_POS;
  };
  return { petX: value("finn_x"), petY: value("finn_y") };
}

export interface PreparedBackground {
  name: string;
  data: Uint8Array;
}

/** Datei pruefen: 80x80-GIF, hoechstens 1 MB (wie tools/make_background.py es erzeugt) */
export async function prepareBackground(file: File): Promise<PreparedBackground> {
  const data = new Uint8Array(await file.arrayBuffer());
  const size = gifSize(data);
  if (!size) throw new Error("Das ist kein GIF.");
  if (size.width !== BACKGROUND_SIZE || size.height !== BACKGROUND_SIZE) {
    throw new Error(
      `Ein Hintergrund muss 80 × 80 Pixel groß sein (dieses GIF: ${size.width} × ${size.height}). ` +
        "Erzeugen mit tools/make_background.py.",
    );
  }
  if (data.length > BACKGROUND_MAX_BYTES) throw new Error("Ein Hintergrund darf höchstens 1 MB groß sein.");
  return { name: deviceFileName(file.name), data };
}

export async function uploadBackground(bg: PreparedBackground, onProgress?: (sent: number, total: number) => void) {
  await uploadGif(bg.data, bg.name, onProgress, BACKGROUND_DIR);
  await rescan();
}

// ---------------------------------------------------------------- Tiere

export interface DevicePet {
  /** Ordnername */
  id: string;
  name: string;
  /** Bilder schauen nach links (pet.json "facing"); die Firmware spiegelt sonst auf ihre Blickrichtung */
  artLeft: boolean;
  anims: number;
  bytes: number;
  /** Vorschau: idle.gif (Bild 1 = Blinzeln) */
  idle: PreviewFile | null;
  /** Fehlende Pflicht-Animationen */
  missing: string[];
}

export async function listPets(): Promise<DevicePet[]> {
  const folders = (await list(PET_DIR)).filter((f) => f.dir && !f.name.startsWith("."));
  const pets: DevicePet[] = [];
  for (const folder of folders) {
    const dir = `${PET_DIR}/${folder.name}`;
    const files = await list(dir);
    const gifs = files.filter((f) => !f.dir && isGifName(f.name));
    const has = (anim: string) => gifs.some((g) => g.name.toLowerCase() === `${anim}.gif`);
    const idle = gifs.find((g) => g.name.toLowerCase() === "idle.gif");
    let meta: { name?: unknown; facing?: unknown } = {};
    if (files.some((f) => f.name.toLowerCase() === "pet.json")) {
      try {
        meta = JSON.parse(new TextDecoder().decode(await readGif("pet.json", dir)));
      } catch {
        /* ohne pet.json: Ordnername, Standardwerte */
      }
    }
    pets.push({
      id: folder.name,
      name: typeof meta.name === "string" && meta.name ? meta.name : folder.name,
      artLeft: meta.facing === "left",
      anims: gifs.length,
      bytes: files.reduce((sum, f) => sum + f.size, 0),
      idle: idle ? { name: idle.name, size: idle.size, dir } : null,
      missing: REQUIRED_ANIMS.filter((a) => !has(a)),
    });
  }
  return pets.sort(byName);
}

export async function deletePet(id: string) {
  await device.request("delete_dir", { dir: `${PET_DIR}/${id}` });
}

export interface PreparedPet {
  id: string;
  name: string;
  files: File[];
  bytes: number;
}

/** Ausgewaehlten Tier-Ordner pruefen (pet.json + Animationen, 64x64-GIFs) */
export async function preparePet(selected: File[]): Promise<PreparedPet> {
  // Ordnerauswahl: webkitRelativePath = "<Ordner>/<Datei>"; Unterordner (z. B. Arbeitsdateien) zaehlen nicht
  const top = new Set(selected.map((f) => f.webkitRelativePath.split("/")[0]));
  if (top.size !== 1) throw new Error("Bitte genau einen Tier-Ordner auswählen.");
  const folder = [...top][0];
  const direct = selected.filter((f) => f.webkitRelativePath.split("/").length === 2);
  const json = direct.find((f) => f.name.toLowerCase() === "pet.json");
  if (!json) throw new Error(`Im Ordner „${folder}“ fehlt pet.json – ist das ein Tier-Ordner?`);
  let meta: { name?: unknown };
  try {
    meta = JSON.parse(await json.text());
  } catch {
    throw new Error("pet.json ist kein gültiges JSON.");
  }
  const gifs = direct.filter((f) => isGifName(f.name));
  const missing = REQUIRED_ANIMS.filter((a) => !gifs.some((g) => g.name.toLowerCase() === `${a}.gif`));
  if (missing.length) throw new Error(`Es fehlen Animationen: ${missing.join(", ")}.`);
  for (const gif of gifs) {
    if (gif.size > PET_GIF_MAX_BYTES) throw new Error(`${gif.name} ist größer als 512 KB.`);
    const size = gifSize(new Uint8Array(await gif.slice(0, 16).arrayBuffer()));
    if (!size || size.width !== PET_SIZE || size.height !== PET_SIZE) {
      throw new Error(`${gif.name} ist kein GIF mit 64 × 64 Pixeln.`);
    }
  }
  const id = folderId(folder);
  const files = [...gifs, json]; // pet.json zuletzt: erst mit ihr ist das Tier vollstaendig
  return {
    id,
    name: typeof meta.name === "string" && meta.name ? meta.name : id,
    files,
    bytes: files.reduce((sum, f) => sum + f.size, 0),
  };
}

export async function uploadPet(pet: PreparedPet, onProgress?: (sent: number, total: number) => void) {
  const dir = `${PET_DIR}/${pet.id}`;
  let done = 0;
  for (const file of pet.files) {
    const data = new Uint8Array(await file.arrayBuffer());
    await uploadGif(data, file.name, (sent) => onProgress?.(done + sent, pet.bytes), dir);
    done += file.size;
  }
  await rescan();
}

/** Ordnername auf dem Geraet: Kleinbuchstaben, Ziffern, - und _ (hoechstens 32 Zeichen) */
function folderId(name: string): string {
  const clean = name
    .toLowerCase()
    .normalize("NFKD")
    .replace(/[̀-ͯ]/g, "")
    .replace(/[^a-z0-9_-]+/g, "_")
    .replace(/^[_.-]+|_+$/g, "")
    .slice(0, 32);
  return clean || "tier";
}

// ---------------------------------------------------------------- GIF-Hilfen

/** Breite und Hoehe aus dem GIF-Kopf (null, wenn es kein GIF ist) */
function gifSize(data: Uint8Array): { width: number; height: number } | null {
  if (data.length < 10 || String.fromCharCode(...data.subarray(0, 4)) !== "GIF8") return null;
  return { width: data[6] | (data[7] << 8), height: data[8] | (data[9] << 8) };
}

/** Alle Kommentar-Bloecke eines GIFs als Text */
function gifComments(data: Uint8Array): string {
  if (!gifSize(data)) return "";
  let pos = 13;
  if (data[10] & 0x80) pos += 3 * (2 << (data[10] & 7)); // globale Farbtabelle
  let text = "";
  const skipSubBlocks = (collect: boolean) => {
    while (pos < data.length && data[pos] !== 0) {
      const n = data[pos];
      if (collect) text += String.fromCharCode(...data.subarray(pos + 1, pos + 1 + n));
      pos += n + 1;
    }
    pos++; // Abschluss-Block
  };
  while (pos < data.length) {
    const block = data[pos++];
    if (block === 0x21) {
      const label = data[pos++];
      skipSubBlocks(label === 0xfe);
      if (label === 0xfe) text += " ";
    } else if (block === 0x2c) {
      const flags = data[pos + 8];
      pos += 9;
      if (flags & 0x80) pos += 3 * (2 << (flags & 7)); // lokale Farbtabelle
      pos++; // LZW-Mindestgroesse
      skipSubBlocks(false);
    } else {
      break; // 0x3B = Ende
    }
  }
  return text;
}
