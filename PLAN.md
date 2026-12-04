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

## Später

- macOS-Unterstützung (Medientasten funktionieren bereits; Makro-Tastenkombis Strg → Cmd)
- **Konfigurations-App für den PC** (geplant): Makros anlegen, Einstellungen, evtl. GIF-Übertragung über USB-Seriell
- Optional: Uhr (WLAN/NTP oder vom PC), Bluetooth, Gehäuse

## Arbeitsweise

- Claude kompiliert (`pio run`) und behebt Build-Fehler; Flashen und Testen am Gerät macht der Nutzer.
- Vor dem Flashen den seriellen Monitor schließen (Port nur einmal belegbar).
- Falls das Board beim Flashen nicht erkannt wird: BOOT gedrückt halten und USB einstecken bzw. RESET drücken.
- Jeden funktionierenden Stand per Git sichern (Repo: github.com/hschoofs/Makropad).
- Serieller Monitor: Systeminfos erscheinen beim Verbinden und auf Eingabe von `i`.
- Texte mit Umlauten: Schriften `font_de_14/20/28` (`include/font_de.h`) statt `lv_font_montserrat_N` verwenden.
