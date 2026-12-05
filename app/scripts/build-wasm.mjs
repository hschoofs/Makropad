// Baut die GIF-Umwandlung (Rust-Crate gifconv) als WebAssembly und legt sie in src/lib/gifconv ab.
// Laeuft automatisch vor "npm run dev" und "npm run build". Voraussetzung:
//   rustup target add wasm32-unknown-unknown
import { execFileSync } from "node:child_process";
import { copyFileSync, existsSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const app = join(dirname(fileURLToPath(import.meta.url)), "..");
const crate = join(app, "gifconv");
const built = join(crate, "target", "wasm32-unknown-unknown", "release", "gifconv.wasm");
const target = join(app, "src", "lib", "gifconv", "gifconv.wasm");

try {
  execFileSync("cargo", ["build", "--release", "--target", "wasm32-unknown-unknown"], { cwd: crate, stdio: "inherit" });
} catch (e) {
  console.error("\nWebAssembly-Build fehlgeschlagen. Ist das Ziel installiert?  rustup target add wasm32-unknown-unknown\n");
  if (!existsSync(target)) process.exit(1);
  console.error("Verwende die vorhandene gifconv.wasm.");
}
if (existsSync(built)) copyFileSync(built, target);
