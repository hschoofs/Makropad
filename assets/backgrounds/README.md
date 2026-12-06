# Hintergründe für Finn

Pixel-Art 80×80 (auf dem Gerät 3-fach vergrößert = ganzes Display, gleiche Pixelgröße wie Finn).
Originalfotos liegen in `source/` (nicht im Repository, siehe .gitignore).

**Auf dem Gerät:** die Datei `NAME.gif` auf das USB-Laufwerk in den Ordner `backgrounds/` kopieren, dann
Einstellungen → Hintergrund wählen (wirkt beim Schoner-Motiv „Katze“). Finns Position steht als Kommentar im GIF
(`finn_x=12 finn_y=8`); ohne Kommentar sitzt Finn in der Mitte.

Erzeugt mit `tools/make_background.py` aus dem Foto: Ausschnitt → 80×80 → Palette → Rauschen entfernen.
Lichterketten-Punkte werden zu einzelnen Lämpchen, die jeweils mit eigenem Takt langsam aufleuchten und fast ganz verlöschen
(helle Lämpchen mit leichtem Schein auf die Zweige).

```
python tools/make_background.py assets/backgrounds/source/christmas_source.jpg christmas 464 705 220 --finn-x 12
```

| Datei | Inhalt |
|---|---|
| `christmas_80.png` | Weihnachtsbaum mit Ständer und Holzboden, aus eigenem Foto (Ausschnitt x 464, y 705, 220×220 px); Finn sitzt auf dem Boden |
| `christmas/frame_00..23.png` | alle Bilder der Animation (49 Lämpchen) |
| `christmas.gif` | Gerätefassung: 80×80, 24 Bilder à 150 ms (3,6 s Schleife), 238 Farben |
| `christmas_preview.gif` | Vorschau 240×240 mit Finn (12 px nach rechts gerückt, damit der Baum zu sehen ist) |
