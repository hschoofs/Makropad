# Hintergründe für Finn

Pixel-Art 80×80 (auf dem Gerät 3-fach vergrößert = ganzes Display, gleiche Pixelgröße wie Finn).
Originalfotos liegen in `source/` (nicht im Repository, siehe .gitignore).

**Auf dem Gerät:** die Datei `NAME.gif` auf das USB-Laufwerk in den Ordner `backgrounds/` kopieren, dann
Einstellungen → Hintergrund wählen (wirkt beim Schoner-Motiv „Katze“).

**Finns Aussehen pro Hintergrund** steht als Kommentar im GIF, die Werkzeuge schreiben ihn
(`--finn-x`, `--finn-y`, `--shadow`, `--tint`), die Vorschau zeigt Finn genauso wie das Gerät:

| Schlüssel | Bedeutung | ohne Angabe |
|---|---|---|
| `finn_x`, `finn_y` | Finns linke obere Ecke (logische Pixel 0..16) | 8, 8 (Mitte) |
| `shadow` | weicher Schatten unter Finn, Abdunkelung in Prozent | 40 |
| `tint` | Finn im Licht der Szene einfärben: `RRGGBB,Prozent` | keine |

## Weihnachtsbaum (`christmas`)

Erzeugt mit `tools/make_background.py` aus dem Foto: Ausschnitt → 80×80 → Palette → Rauschen entfernen.
Lichterketten-Punkte werden zu einzelnen Lämpchen, die jeweils mit eigenem Takt langsam aufleuchten und fast ganz verlöschen
(helle Lämpchen mit leichtem Schein auf die Zweige). Finn leicht warm eingefärbt (Lampenlicht).

```
python tools/make_background.py assets/backgrounds/source/christmas_source.jpg christmas 464 705 220 --finn-x 12 --tint FFB060,8
```

| Datei | Inhalt |
|---|---|
| `christmas_80.png` | Weihnachtsbaum mit Ständer und Holzboden, aus eigenem Foto (Ausschnitt x 464, y 705, 220×220 px); Finn sitzt auf dem Boden |
| `christmas/frame_00..23.png` | alle Bilder der Animation (49 Lämpchen) |
| `christmas.gif` | Gerätefassung: 80×80, 24 Bilder à 150 ms (3,6 s Schleife), 238 Farben |
| `christmas_preview.gif` | Vorschau 240×240 mit Finn (12 px nach rechts gerückt, damit der Baum zu sehen ist) |

## Winter (`winter`)

Winterabend zur blauen Stunde: Blockhütte mit warm leuchtendem Fenster, verschneite Tannen, Schnee in kühlen
Blautönen (damit Finns weißes Fell absticht). Standbild mit PixelLab erzeugt (`create_image_pixflux`, 80×80),
Schneefall berechnet. Finn leicht bläulich eingefärbt (Abendlicht):

```
python tools/make_snow_background.py assets/backgrounds/winter_80.png winter --finn-x 16 --tint 5070C0,12
```

| Datei | Inhalt |
|---|---|
| `winter_80.png` | Standbild von PixelLab (ohne Schnee in der Luft) |
| `winter/frame_00..79.png` | alle Bilder der Animation |
| `winter.gif` | Gerätefassung: 80×80, 80 Bilder à 100 ms (8 s Schleife); Schnee in drei Ebenen, Finn bei x 16 |
| `winter_preview.gif` | Vorschau 240×240 mit Finn |

## Garten (`garden`)

Sommergarten auf Katzenhöhe: Rasen auf Pfotenhöhe, Birken und ein Laubdach oben, Hecken und Blumenbeete an beiden
Seiten, etwas Himmel. Standbild mit PixelLab erzeugt (`create_image_pro` 80×80, Winterbild als Vorlage für Aufbau
und Stil ohne dessen Farben, Finn als Größenvergleich; Variante 1 von 9). Bewegung berechnet: Wind läuft als Welle
durch die Blätter, Pusteblumen-Samen schweben vorbei.

```
python tools/make_garden_background.py assets/backgrounds/garden_80.png garden
```

| Datei | Inhalt |
|---|---|
| `garden_80.png` | Standbild von PixelLab |
| `garden/frame_00..95.png` | alle Bilder der Animation |
| `garden.gif` | Gerätefassung: 80×80, 96 Bilder à 100 ms (9,6 s Schleife), 108 Farben, 450 KB |
| `garden_preview.gif` | Vorschau 240×240 mit Finn |

## Sternennacht (`night`)

Mondnacht in den Bergen: Himmel in drei Blautönen mit Sichelmond rechts oben, Berge, Tannen an den Seiten, Wiese
auf Pfotenhöhe. Standbild mit PixelLab erzeugt wie der Garten (Variante 6 von 9). Bewegung berechnet: die
9 Sterne aus dem Bild und 26 weitere funkeln einzeln (helle mit kleinem Kreuz), einmal pro Schleife zieht eine
Sternschnuppe unter dem Mond durch, Glühwürmchen kreisen über der Wiese. Finn bläulich im Mondlicht, schwächerer
Schatten:

```
python tools/make_night_background.py assets/backgrounds/night_80.png night --tint 5070C0,15 --shadow 30
```

| Datei | Inhalt |
|---|---|
| `night_80.png` | Standbild von PixelLab |
| `night/frame_00..79.png` | alle Bilder der Animation |
| `night.gif` | Gerätefassung: 80×80, 80 Bilder à 100 ms (8 s Schleife), 66 Farben, 93 KB |
| `night_preview.gif` | Vorschau 240×240 mit Finn |

Die Vorschauen zeigen Finn wie das Gerät nach links schauend (gilt ab dem Garten; ältere Vorschauen noch nach rechts).

Erstellt mit PixelLab (https://pixellab.ai), Nutzung gemäß deren Nutzungsbedingungen.
