# Kim – Arbeitsdateien

Kim ist ein Mensch im dunklen Anzug, der sich wie die Katzen benimmt (putzt sich, frisst vom Boden, rollt sich zum
Schlafen ein). Vorlage ist ein Bild in `source/` (wird nicht hochgeladen). Den Ordner für das Laufwerk erzeugt
`python tools/make_pet.py kim` → `assets/pets/kim/`.

- `kim_64.png` – Grundfigur (stehend, leicht nach rechts gedreht; die Firmware spiegelt). PixelLab `create_image_pro`
  64×64 mit dem Bild als Vorlage für Figur und Kleidung und Finn als Stil- und Größenvorlage, Variante 0 von 16.
  Füße auf Zeile 62 wie die Pfoten der Katzen.
- `kim_sleep_64.png` – eingerollt schlafend (Finns Schlafbild als Haltung), Variante 11 von 16, um 12 Zeilen nach unten
  geschoben.
- `anim/<name>/frame_0..8.png` – PixelLab `animate_image` (8 Bilder, frame_0 = Startbild), dieselben Abläufe wie bei
  den Katzen, auf einen Menschen umgeschrieben (Hände statt Pfoten):
  - von der Grundfigur zurück zur Grundfigur: happy (klatscht), annoyed (verschränkt die Arme), mute (hält sich die
    Ohren zu), hop, petted, zoom, dizzy, yawn, eat (beugt sich zum Boden), groom (leckt die Hand und wischt übers
    Gesicht), stretch, sneeze, play, trick (dreht sich, Arme hoch), startle, swat
  - bored: ohne Endbild, setzt sich und legt sich flach hin
  - lie_down: von der Grundfigur zu `kim_sleep_64.png`; sleep: von `kim_sleep_64.png` zu `kim_sleep_64.png`
  - look: aus zwei Animationen (Kopf hoch, Kopf runter; je Bilder 2–4), Bilder 1–3 hoch, 5–7 runter
  - walk: Bilder 0–8 dreht sich ins Profil (ohne Endbild), 9–16 Schrittfolge vom Profilbild zum Profilbild
- idle (Blinzeln) erzeugt `make_pet.py` selbst aus der Grundfigur (Augen in Zeile 14).

Erstellt mit PixelLab (https://pixellab.ai), Nutzung gemäß deren Nutzungsbedingungen.
