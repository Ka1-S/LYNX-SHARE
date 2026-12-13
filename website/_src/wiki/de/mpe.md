---
source: 47827f9132
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
MPE (MIDI Polyphonic Expression) lässt jede Note ihr eigenes Bending, Slide und ihren eigenen Druck haben, so wie es ein Seaboard, ein Linnstrument oder Push 3 spielt. Es ist eine Ergänzung von LYNX SHARE: FL Studio hat keinen MPE-Schalter. LYNX SHARE bildet MPE auf die Noteneigenschaften ab, die das Piano Roll schon hat.

## Was jede Geste wird

| Am Controller | MIDI-Meldung | Eigenschaft der Note | Wo du es siehst |
|---|---|---|---|
| Den Finger seitwärts schieben oder die Taste biegen | Pitch Bend auf dem eigenen Kanal der Note | `Feinstimmung`, in Cent | Im Lane-Feld des Piano Rolls: `Feinstimmung` |
| Den Finger auf und ab schieben (Slide, Timbre) | CC 74 | `Mod X` | Im Lane-Feld: `Mod X` |
| Nach der Berührung stärker drücken | Channel Pressure | `Mod Y` | Im Lane-Feld: `Mod Y` |

Die Skalen:

- Pitch Bend: Der Bend-Bereich des Member-Kanals beträgt 48 Halbtöne, der Standard der MPE-Spezifikation. Der Fine pitch umfasst -120 bis +120 Cent, ein weiter Bend wird daher bei 1,2 Halbtönen abgeschnitten.
- CC 74: Die Mitte (64) ist `Mod X` 0,5, die Mitte. Niedrigere Werte gehen nach unten Richtung 0, höhere nach oben Richtung 1.
- Pressure: Kein Druck ist `Mod Y` 0,5, voller Druck ist 1. `Mod Y` unter 0,5 sendet keinen Druck.

## Einschalten

1. Öffne `Optionen › MIDI-Einstellungen...` (`F10`).
2. Such das Gerät. Wähle in der ersten Liste, in der `Jeder MIDI-Kanal` steht, `MPE-Controller` (am Ende der Liste).
3. Wähle im Feld daneben die Member-Kanäle, von `Kanal 2` bis `Channels 2-16`. Die untere MPE-Zone nutzt MIDI-Kanal 1 als Master-Kanal und die Kanäle ab 2 für je eine Note.
4. Spiel. Wähle im [Channel Rack](/wiki/channel-rack/) einen Kanal mit einem Instrument, das den Werten folgt.

Der Sampler und der eingebaute Synth von LYNX SHARE folgen Fine pitch, `Mod X` und `Mod Y`. Ein Fremd-Plugin bekommt MPE, wenn `MPE` unter `MIDI` in den `Wrapper-Einstellungen` des Plugin-Fensters an ist. Jede Note geht dann auf einem eigenen MIDI-Kanal von 2 bis 16 hinaus, mit dem Fine pitch als Pitch Bend dieses Kanals, `Mod X` als CC 74 und `Mod Y` als Pressure. Plugins, die das VST3-Per-Note-Tuning lesen, bekommen die Tonhöhe auf diesem Weg.

## Aufnehmen und bearbeiten

Aufgenommene Noten behalten pro Note einen Wert von den dreien. Sie erscheinen als normale Noten im [Piano Roll](/wiki/piano-roll/), und das Lane-Feld bearbeitet sie.

In der Clip-Ansicht des Clip-Start-Layouts zeigt der Tab `MPE` die Kurven jeder Note. Live-Sets mit Per-Note-Expression öffnen sich mit ihren Kurven. Der Tab hat Lanes für `Slide`, `Druck`, `Velocity` und `Release-Velocity`, gewählt über das Menü `Spur zeigen:`. Klicke in einer Lane auf die Linie, um einen Punkt hinzuzufügen, ziehe einen Punkt, um ihn zu verschieben, und doppelklicke ihn, um ihn zu löschen. `B` ist der Draw Mode: Ziehe, um die Kurve zu zeichnen. Die Kurven umfassen Pitch Bend, Slide und Pressure.

## Grenzen

- Es wird nur die untere Zone unterstützt.
- MPE geht nur an Fine pitch, `Mod X` und `Mod Y`. Es ist kein allgemeines Modulations-Routing pro Stimme.
- Es wurde weder mit einer aufgezeichneten Referenz aus einem anderen Programm verglichen noch in den eigenen Tests von LYNX SHARE mit einem echten MPE-Controller ausprobiert.

## Siehe auch

- [MIDI-Controller](/wiki/midi-controllers/)
- [Piano Roll](/wiki/piano-roll/)
- [Layouts](/wiki/layouts/)
