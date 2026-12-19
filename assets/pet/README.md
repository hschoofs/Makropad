# Haustier „Finn“

- `finn_source.jpg` – Ausgangsbild (1024×1024, Schachbrett war ins Bild gerendert)
- `finn_64.png` – bereinigt: echter Alphakanal, Ränder und Farbrauschen entfernt, 64×64 px, 12 Farben,
  1 px dunkler Umriss, Augen nachgezeichnet. Dient als Startbild aller Animationen.
- `anim/<name>/frame_0..8.png` – Animationen von PixelLab (`animate_image`, 64×64, 8 Bilder + Startbild als frame_0)
- `overview.png` – alle Animationen, eine pro Zeile

| Ordner | Bewegung | Einsatz auf dem Gerät |
|---|---|---|
| idle | sitzt, Augen schließen sich | Leerlauf (Blinzeln/Atmen besser per Code) |
| happy | hebt das Kinn, miaut zufrieden | Lauter |
| annoyed | Ohren nach hinten, schmale Augen | Leiser |
| look | schaut hoch (1–3), dann runter (5–7); neu erzeugt aus zwei Animationen (hoch, runter) | Feder beim Scrollen |
| zoom | beugt sich etwas vor | Zoom |
| mute | duckt sich, Ohren flach | Stumm |
| hop | springt hoch, landet | Aktionen (Play/Pause, Weiter, Moduswechsel) |
| petted | Augen zu, Kopf schmiegt sich an (neu erzeugt, Start- und Endbild = Grundbild) | Streicheln |
| dizzy | Kopf kreist, schwankt | Schwindelig |
| yawn | großes Gähnen | Zufälliges Gähnen |
| lie_down | legt sich hin, rollt sich ein | Einschlafen (rückwärts: Aufwachen) |
| sleep | schläft eingerollt, atmet | Schlafschleife (Startbild = lie_down/frame_8) |
| swat | hebt die Pfote und tatzt | Feder beim Scrollen |
| eat | senkt den Kopf zum Boden und frisst (zweiter Versuch, der erste leckte nur das Maul) | Füttern |
| groom | leckt die Pfote und wischt übers Gesicht | Zufall, gute Laune |
| stretch | gähnt und lehnt sich mit der Pfote vor (zweiter Versuch) | nach dem Aufwachen, Zufall |
| sneeze | Augen zu, Kopf ruckt nach vorn | selten zufällig |
| play | tatzt mit den Pfoten vor sich auf den Boden | Wollknäuel, Socke |
| trick | stellt sich auf die Hinterbeine, Pfoten vor der Brust | sehr gute Laune |
| bored | sackt zusammen und legt sich flach hin (Endbild nicht festgelegt; die Firmware hält es und spielt rückwärts) | Langeweile |
| startle | Augen weit auf, Maul auf, lehnt sich zurück | Besucher, Fund |

| walk | Bilder 0–7 steht auf, 8 = steht, 9–16 Schrittfolge (Schleife) | Spazieren (zufällig) |

walk: erst „steht auf“ von der Grundfigur ohne Endbild (Bild 8 davon verlor Farben, daher Bild 7 als Stehbild),
dann die Schrittfolge vom Stehbild zurück zum Stehbild.
Alle anderen außer bored: Start- und Endbild = Grundbild. Mehr als 255 Farben fasst `make_finn_sprites.py` selbst zusammen
(seltene Kantenfarben → nächste behaltene Farbe; die Farben des Grundbilds bleiben immer).

Erstellt mit PixelLab (https://pixellab.ai), Nutzung gemäß deren Nutzungsbedingungen.
