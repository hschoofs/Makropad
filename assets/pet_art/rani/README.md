# Rani – Arbeitsdateien

Rani ist eine langhaarige Glückskatze (Calico) in gedämpften Farben, nach Fotos (die Fotos liegen in `source/`
und werden nicht hochgeladen). Den Ordner für das Laufwerk erzeugt `python tools/make_pet.py rani` →
`assets/pets/rani/`.

- `rani_64.png` – Grundfigur (sitzend, schaut nach rechts wie Finn; die Firmware spiegelt).
  PixelLab `create_image_pro` 64×64 mit Finn als Stilvorlage und drei Fotos als Vorlage, Variante 0 von 16,
  danach die Nase von Hand rosa gefärbt.
- `rani_sleep_64.png` – eingerollt schlafend, ebenso erzeugt (Finns Schlafbild als Vorlage für die Haltung),
  Variante 9 von 16, um 10 Zeilen nach unten auf die Pfotenhöhe geschoben.
- `anim/<name>/frame_0..8.png` – PixelLab `animate_image` (8 Bilder, frame_0 = Startbild):
  - happy: von der Grundfigur zurück zur Grundfigur (Endbild festgelegt)
  - lie_down: von der Grundfigur zu `rani_sleep_64.png`
  - sleep: von `rani_sleep_64.png` zu `rani_sleep_64.png`
  - petted, swat, annoyed, mute, hop: von der Grundfigur zurück zur Grundfigur (hop: zweiter Versuch, der erste
    bäumte sich verdreht auf; anheben geht nicht, die Ohren reichen bis an den oberen Rand)
  - Ereignisse eat, groom, stretch, sneeze, play, trick, startle: von der Grundfigur zurück zur Grundfigur, gleiche
    Beschreibungen wie bei Finn (eat und stretch im zweiten Versuch); bored: ohne Endbild, legt sich flach hin
  - zoom, dizzy, yawn: von der Grundfigur zurück zur Grundfigur
  - walk: wie bei Finn (steht auf ohne Endbild, Bild 7 als Stehbild; Schrittfolge vom Stehbild zum Stehbild)
  - look: aus zwei Animationen zusammengesetzt (Kopf hoch, Kopf runter; je Bilder 2–4), Bilder 1–3 hoch, 5–7 runter
- idle (Blinzeln) erzeugt `make_pet.py` selbst aus der Grundfigur.
- PixelLab hat Rani zu blass gemalt: `make_pet.py` (`rani_color`) macht beim Export die Pfirsich-Flecken kräftiger und
  das Grau dunkler; die Bilder hier bleiben unverändert.

Erstellt mit PixelLab (https://pixellab.ai), Nutzung gemäß deren Nutzungsbedingungen.
