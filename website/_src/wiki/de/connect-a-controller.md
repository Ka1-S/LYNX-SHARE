---
source: b10a71b4f9
review: machine-translated, native review due in 0.1.36 (round 193a)
---
Jedes MIDI-Keyboard und jeder Pad-Controller funktioniert mit LYNX SHARE. Manche richten sich selbst ein. Bei den anderen brauchst du ein paar Klicks pro Regler oder Taste.

## 1. Einschalten

1. Stecke den Controller an und öffne `Optionen › MIDI-Einstellungen...` (`F10`).
2. Hake ihn unter `Eingabegeräte` an. Wird er nicht aufgelistet, klicke auf `Geräteliste aktualisieren`.
3. Drücke eine Taste. Der im [Channel Rack](/wiki/channel-rack/) gewählte Kanal klingt.

Ein Controller zeigt oft zwei oder mehr Ports. Der erste überträgt meist die Tasten und Pads. Ein zweiter, oft mit `DAW`, `MCU` oder `MIDIIN2` im Namen, überträgt die Transporttasten, Fader und Lichter. Hake beide an.

## 2. Prüfen, ob er sich selbst einrichtet

Sieh neben jedem Port auf `Controller-Typ`.

- Ein Profilname in Klammern: Tasten, Fader, Regler, Pads und Lichter sind eingerichtet. Weiter mit Schritt 5.
- `Generischer Controller`: Dein Controller spielt Noten. Verknüpfe seine anderen Bedienelemente wie in Schritt 3 und 4.

Diese haben ein Profil. Die meisten arbeiten über einen zweiten Port, und manche brauchen eine Einstellung am Gerät.

| Controller | Was zuerst zu tun ist |
|---|---|
| Arturia MiniLab 3 | Schalte seinen Port `MiniLab 3 MCU` ein |
| Arturia KeyLab Essential mk3 | Stelle im MIDI Control Center von Arturia den DAW-Modus auf Mackie Control und schalte den Port `MCU/HUI` ein |
| Novation Launchkey MK3 | Hake seinen zweiten Port an (`DAW`) |
| Akai APC Key 25 mk2 | Hake seinen zweiten Port an |
| Akai Fire | Nichts. Wird er nicht am Namen erkannt, wähle `Akai Fire` von Hand |
| Korg nanoKONTROL2 | Starte ihn in einem Mackie-Control-Modus und wähle dann seinen Typ von Hand |
| Ein anderer Controller mit Mackie-Control-Modus | Stelle ihn auf diesen Modus. Wird er nicht am Namen erkannt, wähle `Mackie Control Universal` von Hand |

Die Profile wurden nach den Unterlagen der Hersteller geschrieben. Sie wurden noch an keinem echten Gerät ausprobiert, also [sag uns](https://github.com/Ka1-S/LYNX-SHARE/issues) bitte, wie deines funktioniert.

Der Akai MPK mini hat noch kein Profil. Verknüpfe ihn wie in Schritt 3 und 4.

## 3. Einen Regler oder Fader verknüpfen

1. Klicke in LYNX SHARE mit rechts auf den Regler oder Fader.
2. Wähle `Schnellverknüpfung: einen Regler am Controller bewegen (LYNX)`.
3. Bewege den Regler oder Fader an deinem Controller. Er ist verknüpft, und die Verknüpfung wird mit dem Projekt gespeichert.

Für die Regler eines Instruments öffne das Instrument und mache dasselbe bei jedem Regler.

## 4. Wiedergabe, Stopp, Aufnahme und Clips verknüpfen

1. Wähle `Optionen › MIDI-Zuweisungsmodus`. Im [Clip-Start-Arbeitsablauf](/wiki/layouts/) drücke `Ctrl+M`.
2. Alles, was sich zuweisen lässt, ist eingefärbt. Klicke auf Wiedergabe, Stopp oder Aufnahme. Im Clip-Start-Arbeitsablauf kannst du auch auf einen Clip, eine Szene oder `Session-Aufnahme` klicken.
3. Drücke die Taste oder das Pad an deinem Controller.
4. Schalte `MIDI-Zuweisungsmodus` auf dieselbe Weise aus. Jetzt wirken die Zuweisungen.

Können die Transporttasten deines Keyboards MMC (MIDI Machine Control) senden, wähle das am Keyboard, mit der Gerätenummer 127 (alle) oder 0. Wiedergabe, Stopp und Aufnahme funktionieren dann ohne Verknüpfung, und Zurück- und Vorspulen gehen einen Takt weiter. Ein Druck, der als MMC und zugleich als zugewiesene Note ankommt, zählt einmal. Der Schalter dafür ist `Wiedergabe, Stopp und Aufnahme mit MMC-Tasten (LYNX)` in den MIDI-Einstellungen, standardmäßig an.

## 5. Clips mit den Pads spielen

Wähle `Ansicht › Layout › Clip-Start (Ableton Live)`, um das Clip-Raster zu sehen. Bei einem Akai APC Key 25 mk2, einem Akai Fire oder einem Novation Launchkey MK3 zeigen die Pads einen Teil davon. Bei jedem anderen Controller weist du die gewünschten Pads wie in Schritt 4 zu.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Die Pads von Steps auf Clips umschalten | Shift + Play | Device Lock |
| Einen Clip spielen oder in einen leeren Slot einer scharfgeschalteten Spur aufnehmen | Sein Pad | Sein Pad |
| Eine Szene spielen | Scene Launch, eine Taste pro Reihe | Die Taste `>` spielt die obere Reihe |
| Stoppen | Eine Track-Taste oder Stop All Clips | Stop / Solo / Mute stoppt alle Clips |
| Zu anderen Spuren und Szenen wechseln | Shift + Track-Tasten 1 bis 4 | Die Track- und Szenen-Tasten |

Ein leuchtendes Pad enthält einen Clip. Es wird grün, während der Clip spielt, blinkt, während der Clip auf seinen Einsatz wartet, und ist rot, während er aufnimmt.

## 6. Einen Akai Fire benutzen

Die vier Modustasten legen fest, was die 64 Pads tun.

| Modus | Die Pads |
|---|---|
| STEP | Eine Reihe ist ein Kanal, ein Pad ein Step. Drücken setzt ihn, noch einmal drücken nimmt ihn weg |
| NOTE | Spielen den gewählten Kanal, wie Klaviertasten oder mit einer Quarte pro Reihe. Zum Wechseln SELECT drücken und dann drehen |
| DRUM | Spielen die Pads des FPC, die Slices eines Slicers oder, nach SELECT, ein Pad pro Kanal |
| PERFORM | Spielen die Clips auf dem Bildschirm: das Clip-Raster des Clip-Start-Layouts oder die Playlist im Performance-Modus |

- Drehe SELECT, um durch die Reihen zu gehen. Die GRID-Tasten gehen durch Steps, Oktaven oder Clips.
- Halte das Pad eines Steps und drehe einen Regler, um diesen Step zu ändern: Anschlagstärke, Panorama, Mod X oder Mod Y. SELECT bewegt die Reihen auch, während du ein Pad hältst.
- Die Taste neben den Reglern legt fest, was sie steuern: den Kanal, die Mixerspur oder das Instrument. User 1 sind die Regler 1 bis 4 des Instruments, User 2 die Regler 5 bis 8. Ein von Hand verknüpfter Regler folgt in allen vier deiner Verknüpfung.
- Sind keine Clips auf dem Bildschirm, bleiben die Pads von PERFORM dunkel.

Akai veröffentlicht keine MIDI-Belegung für den Fire, daher folgt sein Profil der [Beschreibung von SEGGER](https://blog.segger.com/decoding-the-akai-fire-part-1/). Auch es wurde noch an keinem echten Gerät ausprobiert. Das kleine Display wird vorerst nicht benutzt.

## Wenn nichts passiert

- Unter Windows kann viele Controller immer nur ein Programm gleichzeitig nutzen. Schließe andere Musikprogramme und die App des Herstellers und klicke dann auf `Geräteliste aktualisieren`.
- Die Lichter bleiben dunkel: Lies die Zeile neben `Controller-Typ`. Sie nennt den Port, an den die Lichter gesendet werden.
- Ein Regler oder Fader eines Profils bewirkt zuerst nichts: Er übernimmt, sobald er den Wert auf dem Bildschirm erreicht, damit nichts springt. Einer, den du von Hand verknüpft hast, ändert den Wert sofort. Schalte `Pickup (Übernahmemodus)` in den MIDI-Einstellungen ein, damit er auch wartet.

Stimmt bei deinem etwas nicht? Bitte [sag es uns](https://github.com/Ka1-S/LYNX-SHARE/issues).

## Siehe auch

- [MIDI-Controller](/wiki/midi-controllers/)
- [Layouts](/wiki/layouts/)
- [Aufnahme](/wiki/recording/)
- [Einen Hardware-Synth spielen](/wiki/hardware-synth/)
