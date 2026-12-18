---
source: db58a76a31
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Sync hält zwei Geräte im selben Tempo und an derselben Stelle im Song. LYNX SHARE kann der Leader sein (es sendet) oder der Follower (es empfängt eine Clock). Beides steht auf der MIDI-Seite: `Optionen › MIDI-Einstellungen...` oder `F10`.

## Leader sein: Sync senden

1. Suche unter `Ausgangsgeräte` dein Gerät. Klicke auf `Geräteliste aktualisieren`, falls es fehlt.
2. Hake `Master-Sync senden` an.
3. Wähle im Feld daneben, was gesendet wird:

| Auswahl | Was es sendet |
|---|---|
| `MIDI Clock` | 24 Impulse pro Viertelnote, mit Start, Continue, Stop und Song Position Pointer. Am besten für Drum Machines, Sequenzer und Modular-Geräte |
| `MTC 24 fps`, `MTC 25 fps` | MIDI Time Code mit Film- oder PAL-Rate |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop)` | MTC mit 30 Bildern pro Sekunde |
| `MTC 29.97 fps (non-drop)`, `MTC 29.97 fps (drop)` | MTC mit der NTSC-Rate |

MTC sendet die Zeit des Songs als Quarter Frames, dazu einen vollen Frame, wenn die Position springt. Nutze es mit Bandmaschinen-artigen Recordern und Videosoftware. Nutze `MIDI Clock` für alles, was nach einem Tempo arbeitet.

4. Drücke Play. Das andere Gerät startet mit LYNX SHARE.

`Versatz (ms)` verschiebt den Sync von -1000 bis 1000 ms. Ein positiver Wert sendet ihn später, ein negativer früher. Nutze das, wenn das Gerät hinterherhinkt. Jeder Ausgang hat seinen eigenen Offset.

`All Notes Off senden` sendet beim Start von LYNX SHARE und nach einem Export eine All-Notes-Off-Nachricht an das Gerät. Springst du mit eingeschaltetem `Plugins beim Transport zurücksetzen` an eine neue Stelle, sendet es außerdem All Notes Off auf jedem MIDI-Kanal (CC 123), damit keine Note hängen bleibt.

## Follower sein: externe Clock

Wähle unter `Externe Synchronisation` in `Sync zu externer Clock` einen Eingang. Der Eingang wird unter `Eingabegeräte` für dich eingeschaltet.

LYNX SHARE folgt dann dem Tempo, Start, Continue, Stop und Song Position Pointer der Clock. Es mittelt das Tempo über einige Schläge, damit es nicht bei jedem kleinen Timing-Wackler springt, und ignoriert Änderungen unter 0,1 BPM. Driftet es vom Beat weg, zieht es mit einer kleinen Tempoänderung zurück. Eine große Lücke lässt es an die richtige Stelle springen.

`Versatz der externen Synchronisation (Millisekunden)` spielt LYNX SHARE bei einem positiven Wert später und bei einem negativen früher. Die Zeile darunter zeigt den Zustand: `Keine Clock`, `Bereit, keine Clock`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM` oder `Clock ist zu schnell!`.

## Gut zu wissen

- LYNX SHARE folgt am selben Eingang auch MIDI Time Code, wenn keine MIDI clock kommt: Es startet an der Position des Timecodes, spielt im eigenen Tempo des Projekts (MTC hat kein Tempo), bleibt innerhalb von zwei Frames daran und stoppt, wenn der Timecode stoppt. Die Zeile darunter zeigt dann "Folgt MIDI Time Code" und die Position.
- Ein Tempo, das von der Clock vorgegeben wird, ändert die Größe von Audioclips nicht. Lege das endgültige Tempo im Projekt fest, wenn das Audio dazu passen soll.
- Du kannst Sync senden und zugleich Noten an einen Hardware-Synthesizer spielen. Siehe [Einen Hardware-Synthesizer spielen](/wiki/hardware-synth/).

## Siehe auch

- [MIDI-Controller](/wiki/midi-controllers/)
- [Einen Hardware-Synthesizer spielen](/wiki/hardware-synth/)
- [Audio einrichten](/wiki/audio-setup/)
