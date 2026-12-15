---
source: 548099bc59
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Um ein Sample in einem anderen Tempo abzuspielen, ohne seine Tonhöhe zu ändern, dehnt LYNX SHARE es. Dafür gibt es mehrere Verfahren, und jedes passt zu einem anderen Klang. Das Ergebnis wird im Hintergrund berechnet und in einem Cache gehalten, deshalb kann das erste Abspielen nach einer Änderung einen Moment dauern.

## Wo du den Modus wählst

| Wo | Welche Modi es listet |
|---|---|
| Das Fenster Channel settings, Abschnitt `Time-Stretching`, das Feld `Modus` | `Resampling`, `Allgemein`, `Drums / Transienten`, `Gesang / mono`, `Schläge`, `Töne`, `Textur`, `Komplex` |
| Die Clip-Ansicht eines Audioclips im [Clip-Launch-Layout](/wiki/layouts/), das Warp-Modus-Feld | `Schläge`, `Töne`, `Textur`, `Re-Pitch`, `Komplex`, `Complex Pro`, darunter nach einer Linie `Allgemein`, `Drums / Transienten`, `Gesang / mono` |
| `Tools › Makros › Alle Audioclip-Kanäle umstellen auf` und `Ausgewählte Audioclip-Kanäle umstellen auf` | `Resampling`, `Allgemein`, `Drums / Transienten`, `Gesang / mono`, `Schläge`, `Töne`, `Textur`, `Komplex` für alle oder für die gewählten Audioclips |

Im Clip-Launch-Layout schaltet der Button `Warp` das Folgen des Tempos ein oder aus. Ist er aus, spielt das Sample mit seiner eigenen Geschwindigkeit. Ein Moduswechsel dort betrifft nur diesen Clip: Spielen andere Clips dasselbe Audio, bekommt er seine eigene Kopie.

## Die Modi

| Modus | Am besten für | Hinweise |
|---|---|---|
| `Resampling` (`Re-Pitch` in der Clip-Ansicht) | Klänge, bei denen eine Tonhöhenänderung in Ordnung ist, etwa ein Tape-Stop-Slowdown, Risers oder Soundeffekte | Tempo und Tonhöhe ändern sich zusammen. Keine Dehnungsartefakte und am schonendsten für die CPU |
| `Allgemein` | Komplette Mixe, Akkorde, Pads, alles mit vielen Klängen gleichzeitig | Der Allround-Modus von FL. Importierte FL-Songs mit einem Sample, das die Tonhöhe hält, spielen meist darin |
| `Drums / Transienten` | Drum-Loops und perkussive Klänge, Zupfklänge | Hält Anschläge scharf. Nimm ihn statt `Allgemein`, wenn du einen Drum-Loop stark beschleunigst |
| `Gesang / mono` | Eine Stimme oder ein Instrument, etwa eine gesungene Linie oder ein Bass | Geschmeidig für einzelne Klänge. Nicht für komplette Mixe |
| `Schläge` | Rhythmische Loops mit deutlichen Schlägen | Schneidet das Audio in Stücke und verschiebt die Stücke. Einstellungen: `Erhalten` (wo geschnitten wird: an den Transienten oder auf einem Raster von 1 Takt bis 1/32), `Loop Off / Loop Forward / Loop Back-and-Forth` dafür, was beim Verlangsamen die Lücke füllt, und `Transienten-Hüllkurve` (ein Fade über jedem Stück) |
| `Töne` | Einzelne melodische Linien, Bass, Soloinstrumente | Auf tonhöhenbehafteten Klang abgestimmt. Einstellung: `Korngröße` |
| `Textur` | Pads, Atmosphären, rauschhafte oder komplexe Klänge, kreative Effekte | Eine granulare Dehnung. Einstellungen: `Korngröße` und `Flux` (wie stark das Timing der Grains zufällig schwankt) |
| `Komplex` | Komplette Songs und gemischtes Material | Der allgemeine Modus für ganze Mixe. Bei großen Dehnungen kann er Drum-Schläge weicher machen |
| `Complex Pro` | Ganze Songs, wenn du sie zusätzlich transponierst | Ergänzt `Formanten` (wie viel vom Stimmcharakter beim Transponieren erhalten bleibt) und `Hüllkurve`. Nur in der Clip-Ansicht |

## Tipps

- Beginne mit dem Modus, der zum Klang passt. Verschmiert das Ergebnis, probiere den nächsten in der Tabelle.
- Eine kleine Tempoänderung (etwa 10 Prozent in beide Richtungen) funktioniert in fast jedem Modus. Bei großen Dehnungen zeigen sich die Unterschiede.
- Bei einem Drum-Loop, der auf doppeltes Tempo beschleunigt wird, hält `Drums / Transienten` oder `Schläge` besser durch als `Allgemein`.
- `Re-Pitch` hat keine eigene Transposition, weil seine Tonhöhe seinem Tempo folgt.
- `Textur` und `Complex Pro` haben eine Einstellung `Klassisch` und eine `Gemessen` für älteres und neueres Verhalten. Ein vor 0.1.30 gespeichertes Projekt behält `Klassisch`. Neue Arbeit nutzt `Gemessen`.

## Wenn das Tempo halb oder doppelt erkannt wird

Eine Tempoerkennung kann einen Loop mit der halben oder doppelten echten Geschwindigkeit hören: einen Beat mit 140 BPM als 70 BPM, oder einen Groove mit 85 BPM als 170 BPM. Der Clip folgt dem Projekt dann im falschen Tempo, und seine Schläge landen auf jeder zweiten Rasterlinie oder dazwischen.

- In `Sample analysieren` (`Tools › Sample analysieren...`) halbieren oder verdoppeln `÷2` und `×2` neben dem Tempo den Wert, bevor du ihn verwendest.
- `Tempo erkennen` fragt nach dem Tempobereich, in dem das Sample am wahrscheinlichsten liegt. Wähle den Bereich mit dem echten Tempo, oder tippe das Tempo ein.
- `Auto-Warp` nimmt zuerst ein Tempo aus dem Dateinamen, etwa `loop 140 bpm`. Ohne eines wird ein Loop bis zu einer Minute als 1, 2, 4, 8 oder mehr Schläge gelesen, die Anzahl, die dem Projekttempo am nächsten kommt. Stelle also das Projekttempo nahe an das des Loops, oder schreibe das Tempo in den Dateinamen, bevor du es startest. Landen die Marker immer noch auf jedem zweiten Schlag, mache es mit `Ctrl+Z` rückgängig, korrigiere das Tempo und starte es erneut.

## Modi von FL Studio und Projekte

FL Studio listet mehr Dehnungsmodi, als LYNX SHARE hat. In einem Projekt aus FL Studio behält ein Audioclip seinen Modusnamen und geht unverändert zurück in die `.flp`, spielt aber mit dem nächstliegenden Modus von LYNX SHARE: die allgemeinen als `Allgemein`, die für Drums oder Transienten als `Drums / Transienten`, die für Mono oder Sprache als `Gesang / mono`. Die Slice-Modi spielen wie `Drums / Transienten`. Der Klang wird nicht identisch mit dem von FL Studio sein, denn die Engine ist eine andere.

Live-Sets behalten den Warp-Modus und die Warp-Marker jedes Clips beim `.als`-Import und -Export, siehe [Umstieg von Ableton Live](/wiki/coming-from-ableton/) und [Projekte importieren](/wiki/importing-projects/).

## Siehe auch

- [Playlist](/wiki/playlist/)
- [Channel Rack](/wiki/channel-rack/)
- [Umstieg von Ableton Live](/wiki/coming-from-ableton/)
