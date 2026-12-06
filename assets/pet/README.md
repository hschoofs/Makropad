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
| look | schaut hoch, dann runter | Scrollen |
| zoom | beugt sich etwas vor | Zoom |
| mute | duckt sich, Ohren flach | Stumm |
| hop | springt hoch, landet | Aktionen (Play/Pause, Weiter, Moduswechsel) |
| petted | Augen zu, Kopf schmiegt sich an | Streicheln |
| dizzy | Kopf kreist, schwankt | Schwindelig |
| yawn | großes Gähnen | Zufälliges Gähnen |
| lie_down | legt sich hin, rollt sich ein | Einschlafen (rückwärts: Aufwachen) |
| sleep | schläft eingerollt, atmet | Schlafschleife (Startbild = lie_down/frame_8) |

Erstellt mit PixelLab (https://pixellab.ai), Nutzung gemäß deren Nutzungsbedingungen.
