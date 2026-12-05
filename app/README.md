# Makropad – App

Konfigurations-App für das Makropad. Eine Oberfläche (SvelteKit + TypeScript) für zwei Wege:

- **Web-App** im Browser (Chrome/Edge, Web Serial API), veröffentlicht auf GitHub Pages
- **Desktop-App** (Tauri 2, Rust) – dieselbe Oberfläche, später zusätzlich Live-Betrieb

## Entwickeln

```powershell
cd app
npm install                                # einmalig
rustup target add wasm32-unknown-unknown   # einmalig (GIF-Umwandlung als WebAssembly)

npm run dev        # Web-App unter http://localhost:1420 (in Chrome/Edge öffnen)
npm run tauri dev  # Desktop-App
```

Voraussetzungen: Node.js, Rust, unter Windows für die Desktop-App die Visual Studio Build Tools (C++).

Web Serial funktioniert nur über HTTPS oder `localhost`. Beim ersten Verbinden fragt der Browser, welches Gerät
freigegeben werden soll; danach verbindet die Seite automatisch.

## Veröffentlichen

Die Web-App baut und veröffentlicht `.github/workflows/pages.yml` bei jedem Push auf `main`
(einmalig: Repository › Settings › Pages › Source: „GitHub Actions“). Lokal ausprobieren:

```powershell
$env:BASE_PATH="/Makropad"; npm run build; Remove-Item Env:BASE_PATH
```

## Aufbau

- `src/lib/serial/` – Port-Schicht: `web.ts` (Web Serial) bzw. `tauri.ts` (Rust-Teil); der einzige Unterschied zwischen den Wegen
- `src/lib/device.svelte.ts` – Verbindung (Suchen, Handshake, Ping, Wiederverbinden) und Protokoll (JSON pro Zeile, siehe `PLAN.md`)
- `src/lib/gifs.ts` – GIFs hochladen/lesen, Vorschau-Zwischenspeicher (IndexedDB)
- `src/lib/gifconv/` – GIF-Umwandlung im Web Worker; `gifconv.wasm` wird aus `gifconv/` gebaut (`npm run wasm`, läuft vor `dev`/`build` automatisch)
- `gifconv/` – Rust-Crate: Bilder auf 240×240 bringen, nur geänderte Bereiche pro Bild speichern (`cargo test` darin prüft mit den GIFs aus `data/gifs`)
- `src-tauri/src/serial.rs` – Desktop-App: Ports auflisten, öffnen, Zeilen durchreichen (ein Thread pro Port)
- `src/lib/pages/` – Seiten (Übersicht, Makros, GIFs, Einstellungen, Konsole)
- `src/lib/symbols.ts` – Symbole wie auf dem Display, erzeugt von `tools/make_app_symbols.py`
- `src/lib/hid.ts` – Tastencodes (HID) mit deutscher Beschriftung

Der serielle Port kann nur von einem Programm gleichzeitig benutzt werden (auch nicht von zwei Browser-Tabs):
zum Flashen oder für den seriellen Monitor in der App unter „Konsole“ die Verbindung trennen.
