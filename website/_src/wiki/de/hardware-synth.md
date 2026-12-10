---
source: 0bccef2fdb
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Ein `MIDI Out`-Kanal macht selbst keinen Klang. Er sendet MIDI an ein Keyboard, Synthesizer-Modul oder eine Drum Machine, die du an den Computer anschließt. LYNX SHARE sendet die Noten in dem Moment, in dem du sie hören würdest, sodass die Hardware mit dem Rest des Songs im Takt bleibt.

## Einrichten

1. Schließe den Synthesizer an. Öffne `Optionen › MIDI-Einstellungen...` (`F10`). Unter `Ausgangsgeräte` sollte dein Gerät stehen. Wenn nicht, klicke auf `Geräteliste aktualisieren`. Die Seite sagt `Keine MIDI-Ausgangsgeräte gefunden.`, wenn nichts angeschlossen ist.
2. Gib dem Gerät eine `Port`-Nummer, zum Beispiel 1. Die Nummer ist nur ein Name, der Kanäle mit Geräten verknüpft.
3. Klicke im [Channel Rack](/wiki/channel-rack/) auf das Feld `+ Kanal hinzufügen` und füge `MIDI Out` hinzu. Es steht im Instrumentenmenü unter `MIDI`.
4. Öffne den Kanal. Setze seinen `Port` auf dieselbe Nummer und wähle den MIDI-Kanal, auf den dein Synthesizer hört (1 bis 16).
5. Schreibe Noten für den Kanal im [Piano Roll](/wiki/piano-roll/) oder spiele ihn. Der Synthesizer spielt sie.

Ein Port kann mehrere Geräte haben, und ein Gerät kann von mehreren Kanälen gespielt werden. Plugins, deren MIDI-Eingangsport dieselbe Nummer hat, spielen den Kanal ebenfalls.

## Was der Kanal sendet

Das Fenster zeigt 72 Regler auf 8 Seiten, 9 Regler pro Seite.

| Element | Was es tut |
|---|---|
| Noten | Note On und Note Off. `Notenfarbe dem MIDI-Kanal zuordnen` sendet jede Note auf dem Kanal ihrer Farbe |
| Patch und `Bank MSB / LSB` | Program Change, mit einem optionalen Bank Select davor |
| Regler | Jeder Regler sendet einen Controller (CC), RPN, NRPN, Channel Aftertouch oder eine Note. Klicke mit rechts auf einen Regler und wähle `Konfigurieren...`, um seinen `Typ`, `Controller`, `Bereich` und `Kanal überschreiben` einzustellen |
| `Panorama, Lautstärke und Tonhöhe senden` | Pan, Lautstärke und Tonhöhe des Kanals gehen als CC 10, CC 7 und Pitch Bend hinaus |
| `Reset` | Sendet All Controllers Off (CC 121) und den Rest des Resets |
| `Alle Reglerwerte jetzt senden` | Im Menü `Optionen`. Sendet den Wert jedes aktiven Reglers erneut |

Regler bewegen sich mit Automation-Clips und Pattern-Events, wie jeder andere Regler. `Presets` lädt und speichert einen Satz Regler als `.fst`-Preset von FL Studio. Deine eigenen Presets stehen unter `Meine Presets`.

## Timing

LYNX SHARE berechnet, wann du jede Note hören würdest: der Beginn des Blocks, plus der Puffer, plus die Ausgangslatenz des Audiogeräts, plus die Verzögerung der Plugins davor. Zu diesem Moment sendet es die Nachricht. Wird auch der Klang deines Synthesizers über das Audiogerät gespielt, bleiben beide zusammen.

Noten, die beim Stoppen der Wiedergabe gehalten werden, werden beendet, damit nichts hängen bleibt.

## Was noch nicht funktioniert

- SysEx-Nachrichten werden nicht an Hardware-Ports gesendet.
- Unter Linux kann eine Nachricht einige Millisekunden zu spät hinausgehen. Mit gesetzter Echtzeit-Priorität ist es zuverlässiger, wie unter [Audio einrichten](/wiki/audio-setup/).
- Es gibt kein kombiniertes Instrument, das MIDI an einen Synthesizer sendet und sein Audio mit Latenzausgleich zurückholt. Schließe das Audio des Synthesizers an einen Eingang an und nutze es auf einem Mixer-Insert, oder nutze ein [Hardware Insert](/wiki/hardware-outputs/).
- Der Weg wurde ohne echten Port mit einem Platzhalter getestet. Melde es, wenn er bei deinem Gerät fehlschlägt.

Um auch die Clock des Synthesizers zu synchronisieren, siehe [Mit Hardware synchronisieren](/wiki/sync-with-hardware/).

## Siehe auch

- [Mit Hardware synchronisieren](/wiki/sync-with-hardware/)
- [MIDI-Controller](/wiki/midi-controllers/)
- [Channel Rack](/wiki/channel-rack/)
- [An Outboard-Geräte senden](/wiki/hardware-outputs/)
