---
source: 034d49993c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Die Anzeige `CPU` in der Symbolleiste zeigt, wie viel von einem Prozessorkern das Audio braucht. 100 % heißt, dass ein Kern die ganze Zeit ausgelastet ist, die das Audio dauert. Kommt sie nah an den oberen Rand, knistert der Sound. Die folgenden Schritte gehen vom schnellsten bis zum größten.

## 1. Finde heraus, was schwer ist

1. Öffne `Tools › Plugin-Leistungsmonitor...` (ein Doppelklick auf die Anzeige `CPU` öffnet ihn auch).
2. Spiel den Song ab. Jedes Plugin und jeder eingebaute Effekt ist eine Zeile, mit `Jetzt`, `Mittel`, `Peak`, `Längster` und `Spitzen`.
3. Klicke auf eine Spalte, um zu sortieren. `Nur Plugins` blendet die eigenen Instrumente und Effekte von LYNX SHARE aus. `Einfrieren` hält die Zahlen an, damit du sie lesen kannst, und `Bei Wiedergabe zurücksetzen` beginnt die Durchschnitte bei jedem Druck auf Play neu.
4. Sieh dir `Längster` und `Spitzen` an. Ein Plugin, dessen einzelner Aufruf fast die Hälfte der Zeit eines Puffers braucht, ist das, das den Sound stottern lässt, auch wenn sein Durchschnitt niedrig ist.

Wenn der Sound aussetzt, nennt der Hinweis außerdem den langsamsten Channel oder Effekt in diesem Block. Siehe [Fehlerbehebung](/wiki/troubleshooting/).

## 2. Smart disable

Ein Effekt oder Instrument mit Smart disable wird nicht aufgerufen, solange er nichts zu spielen hat, und kostet dann fast nichts. Es ist standardmäßig eingeschaltet.

- In `Optionen › Audioeinstellungen...` hat der Bereich `CPU` die Option `Smart Disable`. Schaltest du sie aus, wird jeder Effekt die ganze Zeit verarbeitet, egal was sein eigener Schalter sagt.
- `Smart Disable für neue Instrument-Plugins` gibt jedem neuen Instrument-Channel den Schalter. Ein Plugin wird dann nicht aufgerufen, solange es keine Noten bekommt und sein Klang 4 Sekunden lang still war.
- Das Menü des Effekt-Slots und das Menü des Plugin-Fensters haben `Smart Disable` für ein einzelnes Plugin.
- `Tools › Makros › Smart Disable für alle Plugins umschalten` schaltet es für alle auf einmal ein. LYNX SHARE zeigt einen Tipp mit diesem Eintrag, wenn es bei vielen Effekten aus ist.

Ein Plugin mit langem Ausklang, etwa ein Hall, spielt weiter, bis sein Ausklang leise ist. Bei einem Plugin, das von allein Klang erzeugt (ein Instrument ohne Noten, ein Rauschgenerator), sollte es nicht eingeschaltet sein.

## 3. Schwere Effekte

Die meisten eigenen Effekte von LYNX SHARE kosten wenig. Einige sind deutlich schwerer als der Rest, vor allem die, die viel modellieren oder auf dem ganzen Spektrum arbeiten: zum Beispiel `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism` und die langen Hallräume. Auch mehrere Instrumente wie `Kepler`, `Morphine` und `Ogun` sind schwer.

- Nutze einen davon auf einem Bus statt auf jedem Channel.
- Dreh die Qualität oder das Oversampling eines schweren Effekts herunter, während du schreibst, und für den Export wieder hoch.
- `Resampling-Qualität` in `Optionen › Audioeinstellungen...` kostet ab 64 Punkten mehr. Ein Export nutzt immer 32-Punkt-Sinc.
- Friere einen schweren Channel ein: Klicke im Channel Rack mit rechts darauf und wähle `Einfrieren`. Siehe [Channel Rack](/wiki/channel-rack/).

## 4. Puffergröße

In `Optionen › Audioeinstellungen...` gibt eine größere `Puffergröße` der CPU mehr Luft und weniger Knistern, eine kleinere reagiert schneller, wenn du ein Keyboard spielst. Erhöhe sie beim Mischen und senke sie beim Aufnehmen. Siehe [Audio einrichten](/wiki/audio-setup/).

## 5. Render ahead

`Vorausberechnen (weniger CPU bei kleinen Puffern)` steht im Bereich `CPU` von `Optionen › Audioeinstellungen...`. Es ist standardmäßig eingeschaltet. Spuren, die niemand live spielt, werden auf einem anderen Thread etwas im Voraus gerendert, sodass ein schweres Projekt einen kleinen Puffer halten kann. Die Eingänge, die Channels, die du spielst, und alles, was sie speisen, bleiben in Echtzeit. Eine Änderung an einer der anderen Spuren kann bis zu etwa 25 ms zu spät zu hören sein. Stört dich das, schalte es aus.

`Multithread-Verarbeitung der Generatoren` und `Multithread-Verarbeitung des Mixers` stehen im selben Bereich. Sie können auf einem Computer mit mehreren Kernen die CPU-Leistung steigern.

## Wie groß ist der Unterschied?

Auf dem Computer des Autors laufen die Demo-Projekte Thief und Exoplanet von FL Studio in LYNX SHARE mit etwa dem 0,4-Fachen der CPU, die sie in FL Studio brauchen. Ein Live-Set mit schweren Hallräumen läuft mit etwa dem 0,6-Fachen seiner CPU in Live. Das sind Messungen auf einem Computer, kein Versprechen, und deine Plugins entscheiden den Rest.

## Verwandt

- [Richte dein Audio ein](/learn/audio-setup/)
- [Fehlerbehebung](/wiki/troubleshooting/)
- [Channel Rack](/wiki/channel-rack/)
