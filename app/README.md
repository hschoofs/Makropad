# Makropad – PC-App

Konfigurations-App für das Makropad (Tauri 2 + SvelteKit + TypeScript, Rust für die USB-Seriell-Verbindung).

## Entwickeln

```powershell
cd app
npm install        # einmalig
npm run tauri dev  # App starten (Änderungen an der Oberfläche werden sofort übernommen)
```

Voraussetzungen: Node.js, Rust, unter Windows die Visual Studio Build Tools (C++).

## Aufbau

- `src-tauri/src/device.rs` – findet das Makropad, hält die Verbindung, Protokoll (JSON pro Zeile, siehe `PLAN.md`)
- `src-tauri/src/lib.rs` – Befehle für die Oberfläche (`device_status`, `device_request`, `device_set_paused`)
- `src/lib/device.svelte.ts` – Verbindungszustand und Anfragen für die Oberfläche
- `src/lib/pages/` – Seiten (Übersicht, Makros, Einstellungen, Konsole)
- `src/lib/symbols.ts` – Symbole wie auf dem Display, erzeugt von `tools/make_app_symbols.py`
- `src/lib/hid.ts` – Tastencodes (HID) mit deutscher Beschriftung

Der serielle Port kann nur von einem Programm gleichzeitig benutzt werden: zum Flashen oder für den
seriellen Monitor in der App unter „Konsole“ die Verbindung trennen.
