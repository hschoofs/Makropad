# Makropad – Projektplan

Makropad auf Basis des **Elecrow CrowPanel 1.28" HMI ESP32 Rotary Display**
(240×240 IPS rund, Touch, Drehgeber mit Druckfunktion, RGB-LED-Ring).

## Getroffene Entscheidungen

| Thema | Entscheidung |
|---|---|
| Architektur | **Variante A:** reines USB-HID (Mediensteuerung), **keine PC-App**. Firmware so strukturieren, dass eine PC-App (Variante B, über USB-Seriell) später ergänzt werden kann. |
| Verbindung | USB (Bluetooth evtl. später) |
| Betriebssystem | zuerst Windows, später auch macOS |
| Toolchain | PlatformIO in VS Code |
| Framework | Arduino, `espressif32@6.5.0` (= Arduino-ESP32-Core 2.0.14) |
| UI | LVGL 8.3.11 + LovyanGFX 1.3 (Elecrows neue Beispiele nutzen Core 3.x/LVGL 9 – bewusst nicht übernommen, da Core 3.x in PlatformIO nur per Community-Fork) |
| Uhr / WLAN | **vorerst weggelassen** |
| Ruheanzeige | Bildschirmschoner (einfache Animation), später GIFs |
| PC-App | **Eine Oberfläche, zwei Wege:** Web-App auf GitHub Pages (Chrome/Edge, Web Serial) für Einstellungen, Makros, GIFs und später Firmware-Update; **Tauri**-Desktop-App mit derselben Oberfläche zusätzlich für den Live-Betrieb. macOS wird nur mitgebaut, getestet später. |
| Verbindung App ↔ Gerät | **USB-Seriell (CDC)**, zeilenbasiertes JSON-Protokoll. Gerät wird automatisch erkannt. |
| USB-Laufwerk | bleibt als Notlösung; ausgegraut, solange die App verbunden ist |

## Hardware-Hinweise

- MCU: ESP32-S3R8, 16 MB Flash, 8 MB OPI-PSRAM (am Gerät bestätigt)
- Display: GC9A01, 240×240, rund, SPI 80 MHz, Backlight-PWM auf GPIO 46
- **GPIO 1 und 2 müssen HIGH sein** (Stromversorgung Display)
- Touch: CST816D, I2C-Adresse 0x15 (Elecrow nutzt `Wire1`)
- Drehgeber mit Taster, LED-Ring = 5× WS2812 (GRB) auf GPIO 48
- Alle Pins in `include/pins.h`, abgeglichen mit Elecrows `example/Arduino/RotaryScreen_1_28/RotaryScreen_1_28.ino`
- PlatformIO-Board: generisches `esp32-s3-devkitc-1`; Flash, PSRAM, USB-Modus und Partitionen werden in
  `platformio.ini` überschrieben.

## MVP-Funktionen

| Eingabe | Aktion (HID Consumer Control) |
|---|---|
| Drehen rechts / links | Lauter / Leiser (mit Beschleunigung bei schnellem Drehen) |
| Klick | Stumm an/aus |
| Doppelklick | Play/Pause |
| Langer Druck | Nächster Titel |

Display:
- Bei Bedienung: Lautstärke-Overlay (Bogen am Rand + Symbol lauter/leiser/stumm).
  Hinweis: Ohne PC-App ist die echte Lautstärke unbekannt → nur Richtung/Aktion anzeigen, keinen %-Wert.
- **Nach 5 Sekunden ohne Eingabe:** Bildschirmschoner (einfache Animation, z. B. rotierender Farbverlaufs-Ring).
- Optional: nach längerer Inaktivität Hintergrundbeleuchtung dimmen.

LED-Ring: kurze Rückmeldung beim Drehen, rot bei Stumm (Stumm-Status nur „umgeschaltet“, nicht garantiert synchron).

## Technische Eckpunkte

- USB als Composite-Gerät: HID (Consumer Control, später Keyboard) + CDC-Seriell für Debug-Ausgaben
  (`ARDUINO_USB_MODE=0`, `ARDUINO_USB_CDC_ON_BOOT=1`).
- Partitionstabelle mit **LittleFS** reservieren (für spätere GIFs).
- Encoder: Entprellung, Beschleunigung, Drehrichtung konfigurierbar.
- Taster: Erkennung von Klick / Doppelklick / Langdruck.
- Bildschirmschoner als austauschbares Modul (einfache Animation jetzt, GIF-Player später).

Geplante Modulstruktur:

- `input` – Encoder + Taster, Gesten-Erkennung
- `hid` – USB-Mediensteuerung
- `ui` – Lautstärke-Overlay, Bildschirmschoner, Inaktivitäts-Timer
- `leds` – LED-Ring-Rückmeldung
- `config` – Einstellungen (Timeouts, Drehrichtung, Schrittweite)

## Umsetzungsreihenfolge

0. ~~Werks-Firmware sichern~~ – auf Wunsch übersprungen
1. ✅ Projektgerüst: `platformio.ini` (16 MB Flash, PSRAM, USB-Modus, LittleFS-Partition), serielle Debug-Ausgabe
2. ✅ Encoder und Taster mit Gesten-Erkennung
3. ✅ Lautstärke- und Medientasten per USB-HID an Windows (mit Beschleunigung)
4. ✅ UI: Display + LVGL, Aktions-Overlay, Bildschirmschoner (drei rotierende Ringe), 5-s-Inaktivitäts-Timer
5. ✅ LED-Ring: wandernde LED beim Drehen, Aufblitzen bei Stumm (rot) / Play / Weiter, im Bildschirmschoner gedimmt statisch
6. ✅ Touch + Modi: Wischen links/rechts wechselt Modus, Tippen weckt. Modi (Farbe für Display + LEDs, in `include/mode.h`):
   - **Lautstärke** (grün): Lauter/Leiser, Klick = Stumm
   - **Scrollen** (lila): Mausrad, Klick = Stumm
   - **Zoom** (orange): Strg + Ziffernblock-Plus/-Minus, Klick = Strg+0.
     Strg + Mausrad funktionierte unter Windows nicht (kam nur als Scrollen an, auch mit Pausen).
   - Doppelklick/Langdruck überall Play/Pause bzw. Weiter
7. ✅ GIFs im Bildschirmschoner: LVGL `lv_gif`, Datei wird beim Start des Bildschirmschoners in den PSRAM geladen,
   mehrere GIFs reihum, Fallback auf Ringe. Test-GIF: `tools/make_test_gif.py` (rotierendes Farbrad).
8. ✅ USB-Laufwerk: GIF-Speicher ist FAT (Partition `storage`), PC sieht ihn als USB-Stick (MSC).
   Board und PC teilen eine Sektor-Schicht mit 4-KB-Schreibcache; Board liest nur, bindet nach PC-Schreibzugriffen neu ein.
   Laufwerk nur auf Wunsch sichtbar (Einstellungen), schliesst nach 60 s ohne Schreibzugriff. GIFs im Hauptverzeichnis.
9. ✅ Einstellungsseite (nach unten wischen): USB-Laufwerk, Helligkeit (stufenlos), LEDs (stufenlos, gamma-korrigiert),
   Bildschirmschoner-Zeit, Ruhezustand (Display + LEDs aus), Scrollrichtung. Gespeichert im NVS (`src/settings.cpp`).
   Antippen wertet die eigene Touch-Erkennung aus (LVGL-Klicks liessen sich durch Wischen ausloesen).
10. ✅ Makro-Seite (nach oben wischen, nach unten wischen schließt): 6 runde Tasten im Kreis, Drehen wählt,
    Klick oder Antippen führt aus. Makros als Daten in `src/macros.cpp` (Name, Symbol, Modifier, HID-Code):
    Mikrofon stumm (Win+Alt+K), Bildschirmfoto (Win+Umschalt+S), PC sperren (Win+L),
    Task-Manager (Strg+Umschalt+Esc), Explorer (Win+E), Desktop zeigen (Win+D).
11. ✅ Umlaut-Schrift: `tools/make_umlaut_fonts.py` rendert ÄÖÜäöüß aus Montserrat (14/20/28 px) nach
    `src/font_de.c`; alle anderen Zeichen kommen per Fallback aus den eingebauten Schriften.

## Konfigurations-App (Makropad Studio)

Grundsatz: **Alles wird auf dem Gerät gespeichert**, das Makropad funktioniert ohne App.

Eine Oberfläche (SvelteKit, Ordner `app/`) für zwei Wege:
- **Web-App** (GitHub Pages, Chrome/Edge): Verbindung über die Web Serial API, keine Installation.
  Firefox/Safari können kein Web Serial.
- **Desktop-App** (Tauri): dieselbe Oberfläche, Verbindung über den Rust-Teil; nur sie kann den Live-Betrieb.

Gemeinsam: Protokoll (Anfragen, Ping, Upload) in TypeScript, GIF-Umwandlung als WebAssembly (Rust-Crate `app/gifconv`),
Vorschau-Zwischenspeicher in IndexedDB. Plattformabhängig ist nur der Port (Web Serial bzw. Tauri-Befehle `serial_*`).

Die App hat zwei Betriebsarten:
1. **Einstellen:** öffnen, konfigurieren, schließen.
2. **Live-Daten (optional, Schalter):** läuft im Hintergrund (Taskleiste / Menüleiste, optional Autostart) und
   sendet Lautstärke und aktives Programm. Ohne App: relativer Ring, kein automatischer Profilwechsel.

Funktionen:
- Makros: anlegen, sortieren, Symbol wählen, Tastenkombination aufnehmen (nur im App-Fenster, kein globaler Tastatur-Hook),
  Makro testen, runde Vorschau der Makro-Seite
- GIFs: hochladen (automatisch auf 240×240 zuschneiden/verkleinern, runde Vorschau), löschen, aktivieren/deaktivieren
- Einstellungen des Geräts
- Geräteinfo (Firmware, Speicher), Konsole mit den Protokollausgaben des Geräts
- Sichern/Wiederherstellen der Konfiguration als Datei
- Später: Profile pro Programm, Firmware-Update über die App, mehrere Makro-Seiten, Makro-Arten (Text, Programm starten)
- ✅ Strg ↔ Cmd je nach System (Firmware 0.10.0, siehe „macOS“ unter „Später“)

Sicherheit: keine Treiber, keine Adminrechte, kein Internet, keine Code-Injektion oder Speicherzugriffe auf andere
Programme → für Anticheat-Systeme unauffällig. App ist unsigniert (SmartScreen / Gatekeeper-Warnung beim ersten Start).
Keine Passwörter in Text-Makros (unverschlüsselt auf dem Gerät).

### Konfiguration auf dem Gerät

- Einstellungen: weiterhin NVS (`src/settings.cpp`)
- Makros + GIF-Status: Datei `/makropad.json` auf dem FAT-Speicher; fehlt sie, gelten die eingebauten Standard-Makros
  ```json
  {"macros": [{"name": "PC sperren", "symbol": "eye_close", "mods": 8, "key": 15, "mac_mods": 9, "mac_key": 20}],
   "gifs": {"disabled": ["alt.gif"]}}
  ```
  Symbole als Namen (z. B. `audio`, `image`), das Gerät übersetzt sie in LVGL-Symbole.
  `mac_mods`/`mac_key` (ab 0.10.0): Kürzel für macOS (Win-Bit = Cmd, Alt-Bit = Option); beide 0 = Windows-Kürzel
  mit Strg ↔ Cmd getauscht. Fehlen sie (ältere Datei), nimmt das Gerät für die Kürzel der Standard-Makros deren
  Mac-Kürzel, sonst automatisch.

### Protokoll (USB-Seriell, 115200, eine JSON-Nachricht pro Zeile)

- Anfrage: `{"id": 1, "cmd": "info"}` → Antwort `{"id": 1, "ok": true, ...}` bzw. `{"id": 1, "ok": false, "error": "..."}`
- Zeilen, die nicht mit `{` beginnen, sind Protokollausgaben (Konsole der App)
- Befehle: `info`, `ping`, `get_settings`, `set_settings`, `get_macros`, `set_macros`, `run_macro`,
  `list_gifs`, `set_gif`, `delete`, `upload_begin` / `upload_chunk` (Base64) / `upload_end`, `read` (Datei in Teilen),
  `fw_begin` (`size`) / `fw_chunk` (Base64, der Reihe nach) / `fw_end` (prüft das Image, Neustart ca. 0,5 s nach der Antwort),
  `list` (`dir` → `files: [{name, size, dir}]`), `delete_dir` (ein Tier-Ordner samt Dateien), `rescan` (Hintergründe,
  Tiere und GIFs neu einlesen; nach Uploads in Unterordner nötig)
- Ordner (`dir`) bei `upload_begin`, `read`, `delete`, `list` (ab Firmware 0.8.0, `info.folders`): `""` = Hauptordner
  (GIFs, wie bisher), `backgrounds`, `pets` (nur `list`), `pets/<Ordner>` (Animationen + `pet.json`). Grenzen:
  Hintergrund 1 MB, Tier-GIF 512 KB, `pet.json` 16 KB. Ordner werden beim Hochladen angelegt.
- `info` zusätzlich: `firmware_max_bytes` (Platz für ein Update, 0/fehlt = nicht möglich), `firmware_slot`,
  `firmware_pending` (neue Version auf Probe), `firmware_rolled_back` (letzte neue Version abgestürzt)
- Einstellungen (`get_settings` / `set_settings`): `brightness`, `leds`, `screensaver_s`, `sleep_s`, `sleep_dim` (Display nur dimmen), `scroll_reverse`,
  Farben als Zahl 0xRRGGBB: `mode_colors` (Lautstärke, Scrollen, Zoom), `led_fixed` + `led_color`, `mute_color`, `macro_color`;
  LEDs: `led_flash_ms` (Dauer des Aufleuchtens), `led_ambient` (Grundlicht 0–3), `led_idle` (Schoner: aus/gedimmt/atmen/kreisen),
  `saver_content` (`gifs` oder `cat`), `background` (Datei in `backgrounds/`, leer = keiner),
  `pet` (Ordner in `pets/`, leer = eingebauter Finn), `buttons` (Encoder-Knopf: je Modus `{click, double, long}` mit Aktion `none`, `mute`, `mic_mute`, `play_pause`,
  `next`, `prev`, `zoom_reset` oder `macro:<Index>`), `keys` (externe Tasten ab 0.9.0: je Taste `{click, double, long}`, gleiche Aktionen);
  nur lesend: `*_options_*`, `background_options` (vorhandene Hintergründe), `led_palette` (am Gerät wählbare Farben),
  `button_actions` (feste Aktionen mit Namen), `pet_options` (`[{id, name}]`, zuerst Finn),
  `pet_mood` (Prozent), `pet_mood_text`, `pet_treats`, `pet_treat_max`
- `set_macros` mit optionalem `remap` (neuer Index je altem Makro, -1 = gelöscht): die Knopf-Belegung zieht mit
- Später (Live): `live` mit `volume`, `muted`, `app`
- Die App gilt als verbunden, solange innerhalb von 5 s eine Nachricht kommt (`ping` alle 2 s);
  dann ist das USB-Laufwerk ausgegraut bzw. wird geschlossen.
- Port mit **DTR und RTS an** öffnen. Eine bestimmte DTR/RTS-Folge startet den Bootloader (USBCDC), das normale Öffnen nicht.
- Gerät erkennen: USB-Produktname „Makropad“, sonst Espressif-VID 0x303A.
- Uploads: `upload_chunk` mit max. `chunk_max` Bytes (aus `info`, 4096) als Base64; nach jeder Antwort den nächsten Block senden
  (Empfangspuffer 16 KB, eine Zeile max. 8 KB).
- Fehlercodes (Englisch, die App übersetzt): `bad_json`, `unknown_cmd`, `bad_request`, `storage_unavailable`, `save_failed`,
  `macro_count`, `macro_name`, `macro_symbol`, `macro_key`, `bad_index`, `bad_name`, `bad_size`, `no_space`, `not_found`,
  `io_error`, `no_upload`, `bad_data`, `incomplete`, `busy` (Neustart läuft), `no_slot`, `bad_image`, `bad_dir`,
  `not_empty`
- Firmware: `src/applink.cpp` (Protokoll), `src/devconfig.cpp` (Datei), Testwerkzeug `tools/makropad_cli.py`

### Reihenfolge

1. ✅ Firmware: Konfigurationsdatei (Makros, GIF an/aus) + Protokoll, Laufwerk sperren bei verbundener App; Upload ca. 70 KB/s (Blöcke überlappend, freie Flash-Blöcke werden im Hintergrund vorab gelöscht, Fortschritt auf dem Display)
2. ✅ App-Grundgerüst (Tauri, Ordner `app/`): Gerät finden/verbinden, Einstellungen, Makro-Editor mit Aufnahme und Vorschau, Konsole
3. ✅ GIF-Verwaltung: hochladen mit Umwandlung (Rust `gifconv.rs`: 240×240 Füllen/Einpassen, nur geänderte Bereiche pro Frame, bei Übergröße jedes zweite Bild weglassen), Vorschau (auf der Festplatte zwischengespeichert), löschen, an/aus.
   Serielle Ausgaben der Firmware laufen über `out::` mit Zeitlimit (`Serial.write()` hängt sonst, wenn der PC nicht liest); die App liest und schreibt in einem einzigen Thread (Windows arbeitet Lese- und Schreibzugriffe auf einen Port nacheinander ab) und schreibt mit langem Zeitlimit (ein abgelaufener Schreibvorgang verdoppelte Bytes).
4. ✅ Web-App: Oberfläche ohne Tauri-Abhängigkeit (Port-Schicht Web Serial / Tauri), GIF-Umwandlung als WebAssembly,
   Veröffentlichung auf GitHub Pages per GitHub Actions
5. Live-Betrieb (nur Desktop-App): Hintergrundmodus, Autostart, Lautstärke in %, Profile pro Programm
6. Verteilung: Desktop-Builds für Windows + macOS per GitHub Actions; Firmware-Update über die App (siehe
   „Firmware-Update über die App“); Erstinstallation/Notfall aus der Web-App (ESP Web Tools / esptool-js)

Voraussetzung für die App: Rust + Node.js auf dem Entwicklungs-PC (Installation erst nach Rückfrage).

### Firmware-Update über die App (OTA)

Ziel: Updates ohne Boot-Taste und ohne wechselnden COM-Port. Heute muss der ESP32 zum Flashen in den
ROM-Download-Modus; der meldet sich als anderes USB-Gerät (anderer COM-Port).

- **Weg:** Die App schickt `firmware.bin` über das bestehende Protokoll (wie GIF-Uploads, ca. 70 KB/s → ca. 25 s
  für 1,7 MB, Fortschritt auf dem Display). Die Firmware schreibt sie in den freien OTA-Platz (`esp_ota_*`), die
  laufende Version bleibt unangetastet. `esp_ota_end()` prüft die eingebaute Prüfsumme des Images; nur dann
  `esp_ota_set_boot_partition()` und Neustart. Das Gerät meldet sich mit gleicher USB-Kennung wieder an, die App
  verbindet neu (Web-App ohne neue Port-Auswahl) und liest die Version. Abbruch = alte Version läuft weiter.
- **Partitionen (entschieden: 2 × 2 MB, Laufwerk bleibt):** `factory` (4 MB) wird zu `ota_0` + `ota_1`;
  `otadata` (0x2000) ersetzt das ungenutzte `phy_init` bei 0xE000 (dort schreibt PlatformIO ohnehin `boot_app0.bin`,
  Kabel-Flashen startet also immer `ota_0`). `nvs` und `storage` bleiben unverändert → Einstellungen und Laufwerk
  bleiben erhalten. Einmaliges Flashen per Kabel (letztes Mal mit Boot-Taste).

  ```
  nvs,      data, nvs,      0x9000,   0x5000
  otadata,  data, ota,      0xE000,   0x2000
  ota_0,    app,  ota_0,    0x10000,  0x200000
  ota_1,    app,  ota_1,    0x210000, 0x200000
  storage,  data, fat,      0x410000, 0xBE0000
  coredump, data, coredump, 0xFF0000, 0x10000
  ```

  Grenze: Firmware max. 2 MB (Stand Dezember 2026: 1,63 MB, ca. 390 KB Luft; `board_upload.maximum_size`
  anpassen). Wird es eng: eingebauten Finn aufs Laufwerk verlegen.
- **Versionen:** Firmware meldet ihre Version beim Verbinden; die App vergleicht mit der neuesten veröffentlichten
  Version und bietet das Update an; alternativ Datei auswählen.
- **Veröffentlichen (`.github/workflows/pages.yml`):** Bei jedem Push auf `main`, der Firmware oder App betrifft,
  baut GitHub Actions die Firmware (PlatformIO) und legt sie mit der Web-App auf GitHub Pages ab:
  `firmware/latest.json` (`version`, `file`, `size`, `sha256`, `commit`, `built`) und `firmware/makropad-<Version>.bin`.
  Pages statt Release-Download, weil Pages `Access-Control-Allow-Origin: *` sendet (Web-App und Desktop-App
  können direkt laden). Die App lädt von `https://hschoofs.github.io/Makropad/firmware/` (`UPDATE_URL` in
  `app/src/lib/firmware.svelte.ts`), prüft Größe, SHA-256 und Kennung. Neue Version = `MAKROPAD_FIRMWARE_VERSION`
  in `include/config.h` erhöhen; gibt es `v<Version>` noch nicht, legt der Workflow zusätzlich ein GitHub-Release
  mit der .bin an (Archiv, Notfall). Ohne erhöhte Version bietet die App nichts an.
- **Rückfall:** Die Prüfsumme schützt vor kaputter Übertragung, nicht vor einer Version, die beim Start abstürzt.
  Vor dem Bauen prüfen, ob der Bootloader von Arduino 2.0.14 App-Rollback kann
  (`esp_ota_mark_app_valid_cancel_rollback()`); sonst bleibt die Boot-Taste der Notfallweg.
- **Notfall/Erstinstallation:** weiterhin ROM-Download-Modus (Boot-Taste), in der Web-App per ESP Web Tools.
- **Reihenfolge:** 1. ✅ Partitionstabelle umstellen, einmal per Kabel flashen. 2. ✅ Firmware: Upload-Befehle,
  Fortschritt, Neustart, Versionsnummer. 3. ✅ App: Karte „Firmware“ in der Übersicht (Version, Datei wählen,
  Fortschritt). 4. ✅ GitHub Actions: Firmware auf GitHub Pages (+ Release je Version), App bietet sie an.
- **Stand (Firmware 0.7.0):** `src/ota.cpp` (`esp_ota_*`, sequenzielles Löschen beim Schreiben). Probezeit:
  `verifyRollbackLater()` liefert `true`, damit Arduino die neue Version nicht sofort als gut markiert; nach 15 s
  ohne Absturz `esp_ota_mark_app_valid_cancel_rollback()`. Rollback ist im Arduino-2.0.14-Bootloader aktiv
  (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`). Kennung im Image `MAKROPAD-FIRMWARE:<Version>;` – die App sucht sie
  in der gewählten Datei, lehnt fremde Firmware ab und zeigt die Version vorher an. Version steht in
  `include/config.h` (`MAKROPAD_FIRMWARE_VERSION`). App: `app/src/lib/firmware.svelte.ts`,
  `app/src/lib/components/FirmwareCard.svelte`. Datei zum Testen: `.pio/build/crowpanel/firmware.bin`.

## Später

- macOS-Unterstützung testen (Medientasten funktionieren bereits)
- ✅ macOS (Firmware 0.10.0): Einstellung „System“ (Windows/macOS) im Gerätemenü (System) und in der App
  (Bedienung, Hinweis, wenn die App auf dem anderen System läuft; Einstellung `host_os`: `windows`/`mac`).
  Jedes Makro hat ein Windows- und ein Mac-Kürzel (App: „Automatisch“ = Strg ↔ Cmd getauscht, oder eigenes).
  Mac-Standard: Mikrofon stumm Cmd+Umschalt+M (Teams), Bildschirmfoto Cmd+Umschalt+4, Sperren Ctrl+Cmd+Q,
  Task-Manager → Cmd+Option+Esc (Sofort beenden), Explorer → Cmd+Option+Leertaste (Finder-Suche),
  Desktop zeigen F11. Auf dem Mac: Zoom mit Cmd + Ziffernblock-Plus/-Minus bzw. Cmd+0, „Mikro stumm“
  Cmd+Umschalt+M. Offen: am Mac testen (v. a. Zoom mit Ziffernblock-Tasten, F11, Scrollrichtung bei
  „natürlichem Scrollen“).
- Optional: Uhr (WLAN/NTP oder vom PC), Bluetooth, Gehäuse
- Externe Switches: zusätzliche Tasten am Gerät anschließen, in der App mit Makros belegen.
  Ohne Löten frei: I2C-Stecker GPIO 38 (SDA) / 39 (SCL), UART-Stecker GPIO 43 (TX) / 44 (RX), je MX1.25 4-polig,
  mit Pegelwandler und Pull-ups (Taster gegen GND). Mehr als 4 Taster: Port-Expander am I2C-Stecker (z. B. MCP23017).
  Vorher Pin-Reihenfolge und Spannung (3,3 V / 5 V) am Stecker messen.
  ✅ Firmware 0.9.0: zwei Tasten am I2C-Stecker (Taste 1 = SDA/GPIO 38, Taste 2 = SCL/GPIO 39, je gegen GND,
  interne Pull-ups). Je Taste Klick, Doppelklick, Lang drücken mit denselben Aktionen wie der Encoder-Knopf, aber
  eine Belegung für alle Modi (Standard: Taste 1 Klick = Play/Pause, Taste 2 Klick = Mikro stumm). Ohne
  Doppelklick-Belegung kommt der Klick sofort. Wirkt auch im Menü und auf der Makro-Seite. Gerätemenü „Tasten“,
  App-Karte „Bedienung“ → „Externe Tasten“, Einstellung `keys`.
- ✅ LED-Ring einstellen (Gerätemenü + App): LED-Farbe (Modusfarbe oder feste Farbe), Dauer des Aufleuchtens,
  Grundlicht, Effekt im Bildschirmschoner (aus/gedimmt/atmen/kreisen); in der App zusätzlich eigene Farben für
  Modi, Stumm und Makros. Gerätemenü neu sortiert (Display, LEDs, Scrollrichtung, USB-Laufwerk zuletzt).
- Haustier: siehe Abschnitt „Haustier“
- ✅ Encoder-Knopf belegen (`include/buttons.h`): pro Modus Klick, Doppelklick und Lang drücken mit Nichts,
  Ton stumm, Mikro stumm, Play/Pause, Titel weiter/zurück, Zoom 100 % oder einem Makro. Standard wie bisher
  (Stumm bzw. Zoom 100 %, Play/Pause, Weiter). Gerätemenü „Bedienung“ (gilt für den Modus, aus dem das Menü
  geöffnet wurde; Symbol der gewählten Aktion), App-Karte „Bedienung“ als Tabelle. Mikro stumm = Win+Alt+K
  (Windows 11, Anrufe in Teams & Co.); die HID-Taste „System Microphone Mute“ (Generic Desktop 0xA9) ist unter
  Windows nicht sicher belegt → offen: am Gerät ausprobieren (eigener HID-Bericht nötig). Für andere Programme
  ein Makro mit deren Kürzel. Anzeige: Symbol + Name, Makros in der Makrofarbe, Mikro wie Stumm (rot, Finn hält
  sich die Ohren zu).
- Pixel-Art-Symbole: ✅ 64 Symbole (20×20) in einem PixelLab-Aufruf, einheitlicher Stil (`assets/icons/`,
  `tools/make_icons.py` → `icons::find(name)`); im Menü eingesetzt. Offen: Makros auf die Pixel-Symbole umstellen
  (Symbol-Namen in `makropad.json`, Auswahl in der App aus der Bibliothek), ggf. eigene Symbole hochladen.
- ✅ Gerätemenü überarbeitet (`src/menu.cpp`): drei Ebenen statt einer langen Liste.
  Ring mit Gruppen (Symbol + Name, keine Inhaltsangabe) → Liste der Einstellungen der Gruppe (gewählte groß mit
  Wert, Nachbarn klein, Positionsbogen rechts, „Zurück“ am Ende; Schalter wechseln direkt) → Wert-Seite mit Ring.
  Drehen wählt, Klick öffnet/ändert/bestätigt, nach rechts wischen = zurück, nach oben wischen = schließen,
  Tippen im Ring wählt die Gruppe. Einträge, die gerade nichts bewirken, sind ausgeblendet.
  - Display: Helligkeit, Standby nach, Im Standby (Display Gedimmt/Aus)
  - Modus: Modus (Katze/GIFs, Katze ist Standard), Hintergrund (nur Katze), „Schoner nach“ (nur GIFs)
  - LEDs: Helligkeit, Farbe, Aufleuchten, Grundlicht, Im Standby (Effekt, unabhängig vom Display)
  - Bedienung: Scrollrichtung (später Encoder-Knopf); System: USB-Laufwerk, Geräteinfo
  - Zeitlogik: **Finn schläft = Standby.** Im Katzenmodus gibt es nur eine Zeit („Standby nach“): Finn schläft ein,
    das Display wird gedimmt/aus, die LEDs zeigen ihren Standby-Effekt. Nur im GIF-Modus gibt es zusätzlich
    „Schoner nach“ (GIF-Schoner vor dem Standby; LEDs dann schon im Standby-Effekt). LED-„Gedimmt“ ist nie heller
    als das Grundlicht.
  - App verwendet dieselben Begriffe (Karten Display, Modus, LED-Ring).
  Schriften an einer Stelle (`FONT_SMALL/MEDIUM/LARGE` in `menu.cpp`), damit eine Pixel-Schrift später passt.
- Pixel-Schrift (später entscheiden): PixelLab `create_font` (15 Generierungen, Glyphen 8–64 px) liefert A–Z, a–z,
  0–9 und Satzzeichen, aber keine Umlaute/ß/Leerzeichen → selbst ergänzen, in eine LVGL-Schrift umwandeln; für
  Titel/Namen/Werte, kleine Hinweise bleiben Montserrat.

## Haustier

Eine animierte Pixel-Art-Katze (eigenes Design) als **Schoner-Motiv** neben GIFs und Ringen. Gewählt ist sie
kein Schoner mehr, sondern **immer** der Startbildschirm (auch nach Einstellungen/Makros) und bleibt beim Bedienen sichtbar: Drehen, Klick usw. funktionieren normal, statt der
großen Anzeige erscheint nur eine **kleine Info** (Modus-Symbol, Richtung/Aktion) am Rand. Wischgesten bleiben
wie gehabt (Modus, Einstellungen, Makros).

- **Reaktionen auf die Bedienung:** Lauter → wippt/tanzt, Leiser → Ohren anlegen, Stumm → Ohren zuhalten,
  Scrollen → folgt mit den Augen, Zoom → Lupe, Makro → kleiner Sprung. Wird oft schnell hin und her gedreht,
  wird ihr schwindelig (Spiralaugen, Sternchen, torkelt kurz). Beim Drehen jagt sie einem Wollknäuel nach
  (Spielen passiert nebenbei). Später mit Live-Betrieb: tanzt, wenn Musik läuft.
- **Interaktion per Touch:** Antippen = streicheln (schnurrt, Herzen, LEDs pulsieren rosa),
  lang drücken = Leckerli geben.
- **Pflege sanft:** stirbt nie, wird nie richtig traurig. Stimmung sinkt langsam und steigt durch Streicheln,
  Spielen, Füttern; gut gelaunt mehr Tricks, gelangweilt liegt sie herum. Leckerlis verdient man durch Benutzung
  (z. B. eins pro 100 Lautstärke-Schritte). Später optional ein Tamagotchi-Modus mit echtem Hunger.
- **Zufällige Ereignisse:** häufig gähnen, strecken, niesen, putzen, Schwanz jagen, einschlafen; selten Schmetterling
  oder Vogel, findet etwas (Socke, Knäuel). Mit Uhrzeit (vom PC über die App): abends müde, nachts schläft sie;
  besondere Tage (Weihnachtsmütze, Halloween, Geburtstag).
- **Fortschritt:** Kunststücke für Meilensteine (Zubehör vorerst zurückgestellt); in der App Name, Tierart, Statistik.
- **Grafik:** „Finn“, nach einem Foto als Pixel-Art (64×64, 3-fach vergrößert). Animationen mit PixelLab erzeugt
  (`assets/pet/`, Übersicht in `assets/pet/README.md`), umgewandelt mit `tools/make_finn_sprites.py`.
  Herzen, Sterne und „Z“ aus `tools/make_cat_sprites.py` (dort auch die erste, gezeichnete Test-Katze). Weitere Tiere später.

Reihenfolge:
1. ✅ Sprites (Katze: sitzen, blinzeln, gähnen, schlafen, Reaktionen), Schoner-Motiv „Katze“
   (dann dauerhaft der Startbildschirm, kein Schoner mehr), kleine Modus-Info beim Bedienen, Reaktionen auf die Bedienung, Schwindel, Streicheln
2. ✅ Mehrere Tiere (siehe unten): Animationsliste festgelegt, Tier-System mit Finn + Test-Katze „Tiger“
3. ✅ Stimmung + Leckerlis (in NVS, **ein gemeinsamer Stand für alle Tiere**), Füttern, Verhalten nach Laune
   (`src/petcare.cpp`, siehe „Pflege“ unten) – zunächst mit Ersatz-Animationen.
   ✅ Zufällige Ereignisse (siehe „Ereignisse“ unten). Offen: Laufen
4. Uhrzeit/Datum von der App (Tageszeit, besondere Tage), App-Seite (Name, Statistik, Tier wählen/hochladen)
5. Animationen für alle Tiere gesammelt erzeugen (PixelLab Tier 1)
6. Später: Tamagotchi-Modus, Zubehör (vorerst zurückgestellt: bräuchte pro Bild einen Ankerpunkt am Kopf)

### Pflege (Laune und Leckerlis)

- **Laune** 20–100 (nie richtig traurig), Start 70. Sinkt um 1 je 5 min, solange das Tier wach und zu sehen ist
  (Standby, Menü, GIF-Modus zählen nicht). Steigt: Streicheln +4 (höchstens +20 je 10 min), Füttern +15,
  Benutzung +1 je 100 Schritte. Stufen: fröhlich ab 75, gelangweilt unter 45, dazwischen zufrieden.
- **Verhalten nach Laune** (Aktionen von selbst): fröhlich alle 15–30 s Kunststück (Sterne), Spielen
  (Wollknäuel), Umschauen, Gähnen; zufrieden alle 20–45 s Umschauen, Gähnen, ab und zu Spielen;
  gelangweilt alle 25–50 s hinlegen und liegen bleiben (steht bei Bedienung erst auf), Gähnen.
  Putzen nur mit eigener Animation.
- **Leckerlis:** eins je 100 Drehschritte (Knopf-Aktion = 10 Schritte), höchstens 10; ein neues steigt kurz über
  dem Kopf auf. **Füttern:** Display lang drücken (0,7 s, meldet sich schon beim Halten) → Leckerli liegt vor den
  Pfoten und wird gefressen („Lecker! Noch N“). Nach 3 Leckerlis kurz hintereinander satt (dreht sich weg),
  je 20 min wird eins verdaut. Ohne Leckerli: Hinweis mit den fehlenden Schritten.
- Leckerli-Art je Tier (`pet.json` `"treat": "fish"` oder `"bone"`), Sprites in `tools/make_cat_sprites.py`.
- Anzeige: Gerätemenü Modus → „Laune“ (mit Leckerlis), App-Karte Modus. Gespeichert höchstens einmal pro Minute
  (Füttern sofort), NVS-Bereich `petcare`.

### Effekte und Spielzeug (in `src/pet.cpp`, Figuren in `tools/make_cat_sprites.py`)

- Effekte können ein- und ausblenden (Deckkraft je Ebene) und bewegen sich flüssig im Takt der Firmware; sie hängen
  an den Ankern des Tiers und werden mit der Blickrichtung gespiegelt.
- **Streicheln:** das Tier schließt die Augen und schmiegt sich an (`petted`, neu erzeugt); vier Herzen mit Glanz
  ploppen nacheinander über dem Kopf auf (erst klein, dann groß), steigen schaukelnd und verblassen.
- **Schlaf:** „Z“ in drei Größen steigen abwechselnd vom Kopf zur Bildmitte auf, wachsen, schaukeln, blenden ein und aus.
- **Drehen (alle Modi):** eine türkise Feder (8×17, Kiel oben, schräge Äste, Spitze unten) hängt an einem Faden vor dem Tier und wandert mit jedem Rastschritt hoch/runter
  (lauter bzw. hineinzoomen = hoch, beim Scrollen in Scrollrichtung)
  (3 Pixel, zwischen Ohren und Pfoten). Das Tier folgt ihr mit dem Kopf (Bild aus `look` nach Federhöhe), tatzt
  ab und zu danach, wenn sie tief hängt (`swat`), und einmal, wenn sie still hängt. 4 s nach dem letzten Drehen
  ist sie weg.

### Ereignisse (von selbst, in `src/pet.cpp`)

Teil derselben Auswahl wie die Aktionen nach Laune (gleicher Takt, eigene Gewichte):
- **Strecken** (`stretch`, Ersatz gähnen): ab und zu, nach einem Nickerchen immer, nach dem Wecken manchmal.
- **Niesen** (`sneeze`, Ersatz hüpfen) mit Sprühwölkchen vor der Nase (nicht wenn gelangweilt).
- **Nickerchen:** zufrieden oder gelangweilt und mind. 3 min nicht bedient → schläft 1–3 min, Hintergrund bleibt hell,
  wacht von selbst auf und streckt sich. Wird es währenddessen Standby-Zeit, geht es in den richtigen Schlaf über.
- **Besucher** (selten, etwa alle 5 min, zufällig einer der drei): das Tier erschrickt (`startle`, Ersatz umschauen) und …
  - **Schmetterling** flattert in Wellen über den Kopf → schaut ihm ~5 s nach (oben).
  - **Vogel** landet links, pickt, fliegt weg → schaut ihm nach (unten).
  - **Fundstück** (fröhlich/zufrieden: Socke, gelangweilt: Wollknäuel) fällt herunter → spielt damit.
  Jeder Besuch: Laune +2. Bedienung unterbricht das Tier, der Besucher fliegt trotzdem zu Ende.
- Sprites (Schmetterling, Vogel, Socke, Wölkchen) in `tools/make_cat_sprites.py`.

### Mehrere Tiere

Tiere nach eigenen Fotos (wie Finn) und ausgedachte Charaktere; wechselbar im Gerätemenü (Modus → „Haustier“) und
in der App. Grundsatz: **erst Animationsliste und Technik festlegen, Funktionen mit Ersatz-Animationen bauen,
die Bilder ganz am Ende gesammelt pro Tier erzeugen** (einheitlicher Stil, jede Animation nur einmal pro Tier).

- **Trennung Verhalten / Aussehen:** `pet.cpp` entscheidet *was* passiert (Reaktion, Stimmung, Ereignis) und
  fordert eine Animation mit fester Bedeutung an; das Tier liefert die Bilder dazu. Bedeutungen sind tierneutral
  („stumm“ statt „Ohren zuhalten“) – ein Hund darf es anders zeigen.
- **Ablage:** ein Ordner pro Tier auf dem Laufwerk, `pets/<name>/` mit einem GIF pro Animation (`happy.gif` …)
  und `pet.json`. Finn bleibt zusätzlich eingebaut, damit immer ein Tier da ist. Das gewählte Tier wird beim
  Wechsel einmal in den PSRAM entpackt (ca. 1 s).
- **Flüssigkeit:** GIF ist nur die Verpackung. Beim Laden werden die Bilder in genau das Format entpackt, das Finn
  heute aus dem Flash nutzt (64×64, Palettenindex, 0 = durchsichtig); GIF ist verlustfrei (bis 255 Farben + durchsichtig,
  Finn hat 208). Abspielen und Takt bleiben identisch → **gleich flüssig**. Prüfung: Finn als Ordner exportieren,
  laden und pixelgenau mit dem eingebauten Finn vergleichen. Flüssiger wird es nur durch mehr Zwischenbilder
  pro Animation; Platz ist genug (ein Tier mit ~20 Animationen ≈ 800 KB im PSRAM, nur das aktive Tier;
  Laufwerk 12 MB).
- **Bild-Regeln:** 64×64, eine Palette für alle Animationen eines Tiers, Bild 0 jeder Animation = Grundhaltung
  (nahtlose Übergänge), Pfoten auf gleicher Höhe. „look“: Bilder 1–3 hoch, 5–7 runter. „sleep“ beginnt mit dem
  letzten Bild von „lie_down“. Takt kommt aus der Firmware, `pet.json` darf ihn überschreiben.
- **`pet.json`:** Name, Pfotenhöhe, Schattenbreite, LED-Farbe beim Streicheln, Leckerli-Art (Fisch, Knochen …),
  optional Takt je Animation.
- **Effekte** (Herzen, Sterne, Z, Wollknäuel, Leckerli, Schmetterling) gehören nicht zum Tier, sie gelten für alle.
- **Test-Tier:** die gezeichnete Test-Katze aus `tools/make_cat_sprites.py` – prüft das Wechseln ohne PixelLab.
- **Blickrichtung:** alle Tiere schauen auf dem Display nach links (`config::PET_FACE_LEFT`); Bilder werden beim
  Zeichnen gespiegelt, wenn `pet.json` `"facing"` anders ist (Finn und Rani sind nach rechts gezeichnet).
  Kopf-Effekte sind für „schaut nach rechts“ angegeben und werden mitgespiegelt, die Info-Zeile wechselt die Seite.
- **Neues Tier mit PixelLab (Ablauf, erprobt mit Rani):** Fotos nach `assets/pet_art/<name>/source/`.
  Grundfigur mit `create_image_pro` 64×64 (10 Generierungen, 16 Varianten; Finn als Stilvorlage, Fotos als
  Vorlage), auswählen, von Hand nachbessern. Schlafbild genauso (Finns Schlafbild als Haltung), auf Pfotenhöhe
  schieben. Animationen mit `animate_image` (8 Bilder, 1 Generierung), Endbild festlegen (Grundfigur bzw.
  Schlafbild), damit sie nahtlos zurückkehren; „lie_down“ nur mit festgelegtem Endbild (sonst bleibt sie sitzen).
  Export mit `tools/make_pet.py <name>`.
- **Stand:** `src/pets.cpp` (Laden, Ersatz, eingebauter Finn), `src/pet.cpp` nutzt nur noch Bedeutungen;
  Effekte hängen an Ankern aus `pet.json` (`head`, `sleep_head`, `shadow`). Auswahl im Gerätemenü (Modus →
  Haustier, nur im Haustier-Modus) und in der App (Karte Modus); Protokoll `pet` / `pet_options`.
  Modus heißt jetzt „Haustier“ statt „Katze“, Hinweise nennen das gewählte Tier. Ordner erzeugen mit
  `tools/make_pet.py` (`assets/pets/finn`, `assets/pets/tiger`, Aufbau in `assets/pets/README.md`). Geladen wird
  beim Schließen des Menüs; die Konsole zeigt eine Prüfsumme (Finn vom Laufwerk = eingebauter Finn).
- **Tiere automatisch wechseln:** Einstellung „Tier wechseln“ (Aus / 15 min / 30 min / 1 h / 2 h / 4 h; Gerätemenü
  Modus, App, Protokoll `pet_swap_s` / `pet_swap_options_s`). Ist die Zeit um und das Tier wach und untätig, steht es
  auf und läuft in Blickrichtung aus dem Bild (`walk`, 2 Pixel pro Schritt); unsichtbar wird das nächste geladen
  (eingebauter Finn, dann die Ordner; ein Ordner-Finn zählt nicht doppelt), es kommt von der anderen Seite herein und
  setzt sich. Ohne `walk`: springen, wechseln, freuen. Im Schlaf (auch im Standby mit ausgeschaltetem Display)
  ohne Übergang: das neue Tier schläft weiter bzw. wacht beim Bedienen auf. Bedienung unterbricht den Übergang (nächster Versuch beim
  nächsten ruhigen Moment); lädt das neue Tier nicht innerhalb von 4 s, kommt das alte zurück. Laune und Leckerlis
  gelten weiter für alle Tiere gemeinsam.

**Animationsliste** (Pflicht = jedes Tier muss sie haben; sonst springt der Ersatz ein):

| Datei | Bedeutung | Einsatz | Pflicht | Ersatz | Finn |
|---|---|---|---|---|---|
| idle | Grundhaltung, Bild 1 = Blinzeln | immer | ja | – | ✅ |
| happy | freut sich | Lauter, gute Laune | ja | – | ✅ |
| annoyed | genervt | Leiser | ja | – | ✅ |
| look | schaut hoch/runter (Bilder 1–3 immer höher, 5–7 immer tiefer) | Feder beim Drehen, Umschauen | ja | – | ✅ |
| mute | duckt sich | Stumm, Mikro stumm | ja | – | ✅ |
| hop | springt | Aktionen, Makros, Moduswechsel | ja | – | ✅ |
| petted | genießt | Streicheln | ja | – | ✅ |
| lie_down | legt sich hin (rückwärts: steht auf) | Standby an/aus | ja | – | ✅ |
| sleep | schläft, atmet | Standby | ja | – | ✅ |
| zoom | beugt sich vor | Zoom | nein | look | ✅ |
| dizzy | schwindelig | schnelles Hin und Her | nein | hop | ✅ |
| yawn | gähnt | zufällig, abends öfter | nein | idle | ✅ |
| eat | frisst ein Leckerli | Füttern (Display lang drücken) | nein | happy | ✅ |
| groom | putzt sich | zufällig, gute Laune | nein | idle | ✅ |
| stretch | streckt sich | nach dem Aufwachen | nein | yawn | ✅ |
| sneeze | niest | selten zufällig | nein | hop | ✅ |
| walk | Bilder 0–8 steht auf (8 = steht), ab 9 Schrittfolge (Schleife) | zufällig bei guter/normaler Laune: steht auf, läuft 8 px vor, dreht um (Bild gespiegelt), 16 px zurück, dreht um, zur Mitte, setzt sich | nein | – (ohne eigene: läuft nicht) | ✅ |
| play | spielt mit dem Wollknäuel | viel Drehen, gute Laune | nein | happy | ✅ |
| trick | Kunststück | sehr gute Laune, Meilenstein | nein | hop | ✅ |
| bored | liegt gelangweilt | Stimmung niedrig | nein | lie_down (letztes Bild halten) | ✅ |
| startle | erschrickt / staunt | Schmetterling, Vogel, Fund | nein | look | ✅ |
| swat | tatzt mit der Pfote | Feder beim Drehen | nein | hop | ✅ |

### Hintergründe

- **Format:** Pixel-Art 80×80, 3-fach vergrößert (= ganzes runde Display, gleiche Pixelgröße wie Finn). Die Firmware
  setzt Hintergrund, Finn und Effekte in einem Bild zusammen; der Boden liegt auf Höhe von Finns Pfoten.
- **Animiert:** ruhig, 4–8 Bilder/s (Lichterkette, Regen am Fenster, Kaminfeuer, Sterne, Wolken). Schläft Finn,
  wird der Hintergrund dunkler.
- **Wechselbar:** GIF 80×80 (1 Bild = statisch) im Ordner `backgrounds/` auf dem Laufwerk. Gerätemenü
  „Hintergrund“ (Aus + vorhandene), App-Bereich „Hintergründe“ (Vorschau, Hochladen, Löschen; eigene Bilder werden
  kantenscharf auf 80×80 umgerechnet). Später automatisch nach Tageszeit/Jahreszeit (Uhrzeit aus Phase 3).
- **Info-Zeile** bekommt ein dunkles, halbtransparentes Feld, damit sie auf jedem Hintergrund lesbar bleibt.
- **Inhalte:** mit PixelLab erzeugt oder aus eigenen Fotos (Foto → Pixel-Art → Animation). Originalfotos bleiben
  lokal (`assets/**/source/` ist in .gitignore), nur die fertigen Pixel-Art-Fassungen kommen ins Repository.
- **Stand:** Firmware fertig (Ebene, Menü „Hintergrund“, Ordner `backgrounds/`, dunkles Feld hinter der Info, im
  Schlaf abgedunkelt). Finns Aussehen pro Hintergrund als GIF-Kommentar: Position `finn_x/finn_y`, weicher Schatten
  unter den Pfoten `shadow`, Einfärbung im Licht der Szene `tint` (Werkzeuge: `--finn-x/--finn-y/--shadow/--tint`).
  Hintergründe: Weihnachtsbaum aus eigenem Foto (Lichterkette funkelt), Winterabend von PixelLab (Schneefall),
  Garten von PixelLab (Wind in den Blättern, Pusteblumen-Samen; `tools/make_garden_background.py`),
  Sternennacht von PixelLab (Sterne funkeln, Sternschnuppe, Glühwürmchen; `tools/make_night_background.py`).
- **Ablauf für neue Hintergründe aus eigenen Fotos:**
  1. Zwei Fotos von derselben Stelle auf Katzenhöhe (Handy aufgestützt, knapp über dem Boden): eins **mit** der echten
     Katze dort, wo Finn sitzen soll (Maßstab und Bodenhöhe), eins **ohne** Katze (daraus wird der Hintergrund).
  2. Ausschnitt so wählen, dass die echte Katze so groß ist wie Finn (64 von 80 Pixeln) und ihre Pfoten auf Finns
     Pfotenhöhe liegen → `finn_x/finn_y`.
  3. Umwandeln mit PixelLab `create_image_pro`: leeres Foto als Inhaltsvorlage (`reference_images`), Finn als
     Stilvorlage (`style_image`), damit Kontur, Schattierung und Farben zu Finn passen (80×80: 15 Generierungen,
     9 Varianten). Vergleich mit dem kostenlosen Umrechnen in `tools/make_background.py`.
  4. Störendes (Kabel, Unordnung) mit `inpaint_image` übermalen (PixelLab ab Tier 1).
  5. Bewegung möglichst selbst berechnen (Lichter, Schnee, Regen, Sterne, Kerzenflackern): flüssig und kostenlos.
     KI-Animation (`animate_image`) nur für schwer Berechenbares (Kaminfeuer, Wasser), dann nur den Ausschnitt
     animieren und ins ruhige Bild einsetzen, damit nicht das ganze Bild flimmert.
  6. Schatten und Einfärbung in der Vorschau abstimmen, GIF auf das Laufwerk.
  - Finn selbst wird nicht pro Hintergrund neu animiert: seine 90 Bilder gelten überall.
- **PixelLab:** für die Fotos einen Monat Tier 1 („Pixel Apprentice“, 12 $/Monat, 2.000 Generierungen); höhere
  Stufen bringen nur Musik/Geräusche.
- **Ideen für Hintergründe:** Lieblingsplätze aus der Wohnung (Sofa, Fensterbank mit Regen, Kratzbaum), Kaminabend
  mit Flackern, Sommerwiese mit Schmetterlingen, Sternennacht.
- ✅ **App-Seite „Tiere & Hintergründe“** (`app/src/lib/pages/Scenes.svelte`, Logik `app/src/lib/scenes.ts`):
  runde Vorschau wie auf dem Display (Hintergrund + Grundhaltung des Tiers an `finn_x`/`finn_y` aus dem
  GIF-Kommentar, gespiegelt wie in der Firmware), Karten zum Auswählen (`set_settings` `pet` / `background`),
  Hochladen (Tier = Ordner mit `pet.json` + 64×64-GIFs, Pflicht-Animationen werden geprüft; Hintergrund = 80×80-GIF
  bis 1 MB), Löschen. Vorschauen werden wie bei den GIFs in IndexedDB zwischengespeichert; Finn liegt als
  `app/static/pets/finn-idle.gif` in der App. Schatten und Einfärbung zeigt die Vorschau nicht.
- ✅ Weitere Hintergründe: Fensterbank im Regen (`rain`), Kaminabend (`fireplace`), Sommerwiese (`meadow`),
  je mit eigenem Skript (`tools/make_rain_background.py`, `make_fire_background.py`, `make_meadow_background.py`).
- **Offen:** Wechsel nach Tages-/Jahreszeit; Fotos in der App zu Hintergründen umwandeln.

## Arbeitsweise

- Claude kompiliert (`pio run`) und behebt Build-Fehler; Flashen und Testen am Gerät macht der Nutzer.
- Vor dem Flashen den seriellen Monitor schließen (Port nur einmal belegbar).
- Falls das Board beim Flashen nicht erkannt wird: BOOT gedrückt halten und USB einstecken bzw. RESET drücken.
- Jeden funktionierenden Stand per Git sichern (Repo: github.com/hschoofs/Makropad).
- Serieller Monitor: Systeminfos erscheinen beim Verbinden und auf Eingabe von `i`.
  Läuft die App, belegt sie den Port; in der App „Verbindung trennen“, dann geht der Monitor wieder.
- Texte mit Umlauten: Schriften `font_de_14/20/28` (`include/font_de.h`) statt `lv_font_montserrat_N` verwenden.
