# Pixel-Art-Symbole

64 Symbole, 20×20 Pixel mit Transparenz, alle in einem Aufruf mit PixelLab erzeugt (`create_1_direction_object`,
gleicher Stil für alle). Auf dem Gerät 1-fach (Listen) oder kantenscharf 2-fach (Menü-Ring, Wert-Seite).

Umwandeln für die Firmware (nach Änderungen an den PNGs):

```
python tools/make_icons.py      # -> include/icons.h, src/icons.cpp
```

In der Firmware per Name: `icons::find("sun")`.

| Bereich | Symbole |
|---|---|
| Menü-Gruppen | `monitor` Display, `home_cat` Startbildschirm, `bulb` LEDs, `knob` Bedienung, `gear` System, `close` Schließen, `back` Zurück |
| Einstellungen | `sun` Helligkeit, `moon` Ruhezustand, `lamp` Im Ruhezustand, `cat` Motiv, `picture` Hintergrund, `hourglass` Bildschirmschoner, `bulb_rays` LED-Helligkeit, `palette` Farbe, `stopwatch` Dauer, `orb` Grundlicht, `sparkles` Im Schoner, `updown` Scrollrichtung, `usb` USB-Laufwerk, `info` Geräteinfo |
| Makros (vorbereitet) | `mic_off`, `camera`, `lock`, `chart`, `folder`, `desktop`, `play_pause`, `next`, `volume`, `volume_off`, `keyboard`, `mail`, `globe`, `copy`, `paste`, `save`, `trash`, `search`, `mouse`, `music`, `headphones`, `calendar`, `calculator`, `terminal`, `power`, `refresh`, `star`, `heart`, `chat`, `video`, `undo`, `redo`, `cut`, `edit`, `gamepad`, `brush`, `plus`, `minus`, `ok`, `bell`, `wifi`, `battery`, `paw` |

Erstellt mit PixelLab (https://pixellab.ai), Nutzung gemäß deren Nutzungsbedingungen.
