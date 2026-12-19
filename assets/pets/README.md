# Haustiere

Ein Unterordner pro Tier. Zum Benutzen in der App unter „Tiere & Hintergründe“ → „+ Tier“ den Ordner auswählen
(z. B. `assets/pets/kim`), oder ihn auf das Makropad-Laufwerk nach `pets/` kopieren (z. B. `pets/tiger/`) und am
Gerät unter Einstellungen → Modus → Haustier auswählen.

| Ordner | Tier | Herkunft |
|---|---|---|
| finn | Finn | dieselben Bilder wie der eingebaute Finn (Vorlage und Prüfung des Ladens) |
| tiger | Tiger | gezeichnete Test-Katze aus `tools/make_cat_sprites.py` |
| rani | Rani | PixelLab nach Fotos, Arbeitsdateien in `assets/pet_art/rani/` (alle Animationen) |
| kim | Kim | Mensch im Anzug, PixelLab nach einem Bild, Arbeitsdateien in `assets/pet_art/kim/` (alle Animationen) |

Erzeugt mit `python tools/make_pet.py [finn] [tiger] [rani] [kim]`.

## Aufbau eines Tier-Ordners

- `pet.json`: `name`, `head` [x, y] (Herzen/Sterne), `sleep_head` [x, y] (Schlaf-„Z“),
  `shadow` [x, y, halbe Breite] (unter den Pfoten), `pet_color` (LED beim Streicheln, RRGGBB), `treat`,
  `facing` (`right`/`left`: wohin die Bilder schauen; die Firmware spiegelt auf ihre Blickrichtung, Anker immer
  in Bild-Koordinaten),
  optional `timing` {"happy": 120, …} in ms pro Bild
- `<animation>.gif`: 64×64 Pixel, durchsichtiger Hintergrund, Bild 0 = Grundhaltung.
  Pflicht: idle (Bild 1 = Blinzeln), happy, annoyed, look (Bilder 1–3 hoch, 5–7 runter), mute, hop, petted,
  lie_down, sleep (beginnt mit dem letzten Bild von lie_down, letztes Bild = erstes).
  Freiwillig (sonst Ersatz): zoom, dizzy, yawn, eat, groom, stretch, sneeze, walk, play, trick, bored, startle, swat.
  walk: Bilder 0–8 = aufstehen (8 = steht), ab Bild 9 die Schrittfolge auf der Stelle (Schleife, 8 Bilder);
  die Firmware verschiebt das Tier und spiegelt es beim Umdrehen. Ohne eigenes walk (oder mit weniger als 10 Bildern) läuft es nicht.
- Höchstens 255 Farben pro Tier (alle Animationen zusammen; `make_pet.py` legt seltene Farben auf die nächste,
  die Farben von Grundbild und Blinzeln bleiben), 600 Bilder, 512 KB pro GIF.

Beim Laden schreibt die Firmware eine Prüfsumme in die Konsole. Sie muss mit der von `make_pet.py` übereinstimmen;
Finn vom Laufwerk hat dieselbe Prüfsumme wie der eingebaute Finn.
