---
source: e5e47ce72e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Eine Fader-Anzeige zeigt, wie laut ein Klang in einem Moment ist. Um einen ganzen Song zu beurteilen, brauchst du auch, wie laut er über die Zeit wirkt. LYNX SHARE hat beides: die Spitzenpegelanzeigen des Mixers und eine Lautheitsanzeige, die dem Standard folgt, den Sender und Streamingdienste nutzen (ITU-R BS.1770-4, wie in EBU R 128).

## Die Begriffe

| Name | Was er bedeutet |
|---|---|
| Peak | Der höchste Pegel eines einzelnen Samples. Die Mixer-Anzeigen zeigen ihn, mit kurzem Halten und einem roten Clip-Licht |
| True Peak (dBTP) | Der höchste Pegel, den der Klang zwischen den Samples erreicht, ermittelt mit 4-fachem Oversampling. Er kann höher sein als der Sample-Peak, und daran können ein Wandler oder ein MP3-Encoder übersteuern |
| LUFS | Loudness Units, bezogen auf Vollaussteuerung. Der Klang wird so gewichtet, wie das Ohr ihn hört, daher zählen Bässe weniger. Höher (näher an 0) ist lauter |
| Momentary | Lautheit der letzten 0,4 Sekunden |
| Short-term (`S`) | Lautheit der letzten 3 Sekunden |
| Integrated (`I`) | Lautheit des ganzen Songs seit dem letzten Reset. Stille und sehr leise Stellen bleiben außen vor |
| LRA | Loudness Range: wie stark sich die Lautheit über den Song bewegt, in LU. Ein flacher Pop-Master hat einen kleinen Bereich, ein Filmmix einen großen |
| Korrelation | Wie sehr linke und rechte Seite übereinstimmen: +1 ist Mono, 0 ist breit, unter 0 bedeutet gegenphasig, und bei Mono-Wiedergabe geht Klang verloren |

## Den Master messen

1. Öffne `Optionen › Mixer` und schalte `Lautheitsanzeige neben dem Master (LYNX)` ein. Es steht auch im Menü des Mixers.
2. Spiele den ganzen Song ab, mit dem Master außerhalb des roten Bereichs.
3. Lies `S`, `I` und `TP` im Panel neben dem Master-Streifen ab. `S` ist die Short-term-Lautheit, `I` die Integrated-Lautheit seit dem letzten Reset und `TP` der True Peak. Klicke auf `Reset`, um von vorn zu beginnen.

Das Panel zeichnet Balken, mit einer Linie quer über dem Balken für die Integrated-Lautheit. Ein Wert zeigt nichts, bis genug Klang gemessen wurde, beim Short-term-Wert mindestens 3 Sekunden. Die Anzeige ist standardmäßig aus und kostet keine CPU, wenn sie aus ist.

Das Menü `Ansicht` des Mixers hat außerdem `Spitzenwerte unter den Anzeigen (LYNX)`, das den höchsten Peak unter jedem Streifen ausgibt, und `Korrelationsbalken (LYNX)`. `Alt+click`+Klick auf eine Anzeige löscht alle Clip-Lichter und Peak-Holds auf einmal.

## Die volle Anzeige in Apex Limiter

Klicke in Apex Limiter auf `LUFS`, um Momentary-, Short-term- und Integrated-Lautheit, den Lautheitsbereich und den Peak zu sehen. Ein Feld `Lautheitsziel` zeichnet eine Linie auf die Balken. Zur Wahl stehen `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS` und `-9 LUFS`. Ein Schalter wählt zwischen Sample-Peak und True Peak, und `Reset` startet die Messung neu. Siehe [Plugins](/wiki/plugins/).

## Woran du dich orientierst

| Wo es spielt | Ein üblicher Zielwert |
|---|---|
| Streamingdienste | Etwa -14 LUFS integrated. Viele von ihnen regeln lautere Songs auf etwa diesen Pegel herunter |
| Rundfunk, TV und Radio in Europa | -23 LUFS integrated (EBU R 128) |
| Laute Club- oder Download-Master | -11 bis -9 LUFS, was wenig Dynamikumfang lässt |
| Für alle | True Peak unter -1 dBTP, damit die konvertierte Datei nicht übersteuert |

Zielwerte sind Richtwerte, keine Gesetze. Dienste unterscheiden sich und ändern sie. Prüfe den, für den du lieferst. Eine kleinere Zahl ist kein schlechterer Song: Zielst du zu laut, verlierst du den Punch, und der Dienst regelt ihn trotzdem herunter.

Um einen Zielwert zu erreichen, mische mit laufender Anzeige und nutze dann einen Limiter oder `Datei › Exportieren › Mastern...` (`Ctrl+Alt+M`). Der Master-Export bietet `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS` und `-23 LUFS`. Er hält die Peaks unter -1 dB True Peak und sagt dir, was er getan hat, zum Beispiel `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## Siehe auch

- [Mixer](/wiki/mixer/)
- [Export](/wiki/exporting/)
- [Mixing-Grundlagen](/learn/mixing-basics/)
