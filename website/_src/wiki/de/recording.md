---
source: 8bdc0bcf95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Das Aufnahmefenster fragt, was aufgenommen werden soll: Audio, Noten und Automation, alles, oder Audio in den Audio-Editor](/assets/img/wiki/record-dialog.webp)

Der Aufnahme-Button im Transport oder die Taste `R` schaltet die Aufnahme ein. Beim ersten Mal fragt ein Fenster, was du aufnehmen willst. Audio kommt als Audioclips in die [Playlist](/wiki/playlist/). Noten gehen in das aktuelle Pattern. Die Regler, die du bewegst, werden zu Automation.

## Ein Mikrofon oder ein Instrument aufnehmen

1. Öffne `Optionen › Audioeinstellungen...` und wähle ein Eingabegerät.
2. Öffne den [Mixer](/wiki/mixer/) (`F9`) und wähle ein leeres Insert.
3. Klicke auf das Eingangsfeld über den Effekt-Slots des Inserts und wähle einen Eingang. Stereopaare stehen zuerst, einzelne Kanäle sind mit `(mono)` markiert.
4. Klicke auf den Aufnahme-Scharfschalter neben dem Eingangsfeld oder auf den Punkt in der Symbolreihe unter dem Streifen des Inserts.
5. Drücke `R` und wähle `Audio, in die Playlist als Audioclip`.
6. Drücke Wiedergabe, falls sie nicht von selbst gestartet ist, und spiel.
7. Drücke Stopp. Der Take ist ein Audioclip in der Playlist.

`Shift+R` erledigt die Schritte 4 bis 6 mit einer Taste: Es schaltet das gewählte Insert scharf, nimmt nur Audio auf und startet die Wiedergabe. Drücke es erneut, um zu stoppen.

Ein scharfes Insert braucht keinen Eingang. Ohne einen nimmt es das Audio auf, das in es geleitet wird (Samples, Instrumente, andere Inserts), an der Stelle, die im Menü des Eingangsfelds gewählt ist, standardmäßig `Nach dem EQ`. So kannst du ein Insert in einen Clip bouncen, während du zuhörst. Mit einem Eingang enthält der Take den Eingang und das geleitete Audio zusammen, wie in FL Studio.

Wählst du für ein Insert einen Eingang, obwohl es mehr als diesen Eingang aufnimmt (andere Kanäle, die an es senden, werden mit aufgenommen), fragt LYNX SHARE wie FL Studio, ob auf `Nur externer Eingang` umgeschaltet werden soll. Antworte mit `Ja`, um auf diesem Insert nur den Eingang aufzunehmen.

## Audioaufnahme mit einem Klick

`Tools › Audioaufnahme mit einem Klick` startet einen Take in einem Schritt, wie in FL Studio. Es wirkt auf das gewählte Mixer-Insert. Ist der Master oder nichts gewählt, nimmt es das erste Insert mit einem Eingang oder sonst ein freies Insert.

| Befehl | Was er tut |
|---|---|
| `In den Edison-Audioeditor/-Recorder` | Legt Edison auf das Insert, eingestellt auf Aufnahme beim Start der Wiedergabe, und startet die Wiedergabe. Siehe [Mixer](/wiki/mixer/) |
| `In die Playlist als Audio-Clip` | Wechselt in den Song-Modus, schaltet das Insert scharf, fragt nach seinem Eingang, falls es keinen hat, und startet Aufnahme und Wiedergabe. Bereits scharfgeschaltete Inserts nehmen so auf, wie sie sind |

## Was das Aufnahmefenster anbietet

| Auswahl | Was sie tut |
|---|---|
| `Audio, in die Playlist als Audioclip` | Schaltet das gewählte Mixer-Insert scharf und fragt nach seinem Eingang, falls es keinen hat |
| `Noten und Automation` | Nimmt Noten von einem MIDI-Keyboard oder der Computertastatur auf, außerdem die Regler, die du bewegst |
| `Alles` | Noten, Automation und Audio von den scharfgeschalteten Inserts |
| `Audio, in den Audio-Editor` | Nimmt den Eingang in einen neuen Audio-Editor auf, während der Song läuft |

Hake `Nicht mehr fragen` an, um deine Wahl zu behalten. Danach klickst du mit rechts auf den Aufnahme-Button für den Aufnahmefilter: `Automation`, `Noten`, `Audio`, `Clips` und `Beim Aufnahmestart fragen, was aufgenommen wird`, um das Fenster zurückzuholen.

## Das Eingangsfeld eines Inserts

![Der Mixer mit scharfgeschaltetem Insert 3 und dem Eingangsfeld auf den Eingängen 1 und 2](/assets/img/wiki/mixer-input.webp)

| Einstellung | Was sie tut |
|---|---|
| `Audio-Eingangsquelle` | Der Geräteeingang, den dieses Insert abspielt und aufnimmt, oder `(keine)` |
| `Aufnahme` | Wo der Take abgegriffen wird: `Nur externer Eingang`, `Externer und Mixer-Eingang`, `Nach den Effekten`, `Nach dem EQ`, `Nach Pegel und Panorama` oder `Nach der Spur` |
| `Zusätzlich den trockenen Eingang als zweiten Take aufnehmen (LYNX)` | Behält den unbearbeiteten Eingang neben einem bearbeiteten Take |
| `Externen Eingang abhören` | `Aus`, `Wenn aufnahmebereit`, `Auto (wenn aufnahmebereit, nicht während der Wiedergabe)` oder `An` |
| `Aufnahmeschutz (nicht aufnahmebereit)` | Schützt das Insert davor, versehentlich scharfgeschaltet zu werden |

## Noten aufnehmen

Noten kommen von einem MIDI-Keyboard, der Computertastatur (`Ctrl+T`) oder der Touch-Tastatur und gehen an die gewählten Kanäle im aktuellen Pattern. Siehe [MIDI-Controller](/wiki/midi-controllers/).

- `Aufgenommene Noten mischen` (`Ctrl+B`) entscheidet zwischen Overdub und Ersetzen. An: Neue Noten kommen zu den Noten des Patterns dazu. Aus: Die alten Noten eines aufgenommenen Kanals werden gelöscht.
- `Aufgenommene Noten am globalen Raster quantisieren` steht in den Aufnahmeoptionen.
- `Schritteingabe` (`Ctrl+E`) funktioniert im Stillstand: Jede Note, die du spielst, geht einen Raster-Schritt nach dem anderen ins Pattern. Wie in FL Studio überspringt `Numpad *` einen Schritt (eine Pause) und `Numpad /` geht einen zurück. Halte eine Note und drücke `Numpad *`, um sie jedes Mal einen Schritt länger zu machen. Auch das Sustain-Pedal überspringt einen Schritt. Siehe [Step edit](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `MIDI erfassen` (`Ctrl+Shift+Alt+R`) legt die Noten, die du gerade gespielt hast, ins Pattern, auch wenn die Aufnahme aus war. Siehe [Das gerade Gespielte einfangen](#capture-what-you-just-played).
- Das Sustain-Pedal (CC 64) und das Sostenuto-Pedal (CC 66) halten die Noten, die du spielst, und eine aufgenommene Note dauert, bis das Pedal losgelassen wird. Ein Layer-Kanal gibt das Pedal an seine Kanäle weiter. Ist `Fußpedal steuert Note-Off` unter `Optionen › MIDI-Einstellungen...` aus, geht das Pedal stattdessen als Controller an die Plugins.
- Im Song-Modus bleiben Noten, die in einen Pattern-Clip aufgenommen werden, der länger ist als sein Pattern, dort, wo du sie gespielt hast, und das Pattern wächst. Der Take wird nicht über die ersten Takte des Patterns zurückgefaltet. Ist `Gedehnte Pattern-Clips wiederholen ihr Pattern (LYNX)` an, gehen nur Noten in den Loop, die über Takten gespielt wurden, die schon Noten hatten.

Regler, die du während der Aufnahme bewegst, werden im Song-Modus als Automationsclips geschrieben und im Pattern-Modus als Pattern-Events. Siehe [Automation](/wiki/automation/).

## Aufnahmeoptionen

Die Optionen stehen unter `Optionen › Aufnahme` und im Rechtsklick-Menü des Aufnahme-Buttons.

| Befehl | Taste | Was er tut |
|---|---|---|
| `Einzähler` | `Ctrl+P` | Aus, 1 Takt, 2 Takte oder 4 Takte Metronom, bevor die Aufnahme startet. `Ctrl+P` wechselt zwischen aus und der zuletzt gewählten Länge. Die Wahl bleibt beim Schließen des Programms erhalten; eine neue Installation startet mit 1 Takt, wie FL Studio |
| `Metronom` | `Ctrl+M` | Klick bei der Wiedergabe |
| `Mit dem Start auf die erste Note warten` | `Ctrl+I` | Die Aufnahme wartet, bis du spielst |
| `Loop-Aufnahme` | keine | Die Aufnahme läuft im Loop, statt weiterzulaufen |
| `Audio: Punch-in/out im Loop-Bereich` | keine | Spielt durch die Loop-Region und behält nur das Audio darin |
| `Audio: Pre-Roll` und `post-roll` | keine | Aus, 1, 2 oder 4 Takte, die vor dem Punch-in und nach dem Punch-out gespielt werden |
| `Aufnahme startet die Wiedergabe` | keine | Das Einschalten der Aufnahme drückt auch Wiedergabe |
| `Aufnahmebereitschaft der Inserts beim Aufnahmestopp aufheben` | keine | Scharfgeschaltete Inserts werden nach jedem Take freigegeben |

`Niedrige Latenz bei der Aufnahme` steht im Rechtsklick-Menü des Aufnahme-Buttons und im Insert-Menü des Mixers unter `Aufnahme auf Festplatte`. Standardmäßig ist es aus. Solange ein Insert mit einem Eingang scharf geschaltet ist oder sein Monitoring auf `An` steht, werden die Effekte umgangen, die auf seinem Weg zum Master Latenz hinzufügen. Das ändert nur, was du hörst: Ein Insert behält alle seine Effekte, wenn der Take hinter ihnen abgegriffen wird, zum Beispiel mit `Nach den Effekten`. Die Effekte kommen zurück, wenn das Insert nicht mehr scharf ist.

`Aufnahmen an die Audiolatenz angleichen` (FL Studio: Latency compensation) steht im selben Menü `Aufnahme auf Festplatte` und ist standardmäßig an, wie in FL Studio. Es verschiebt jeden Take um die Rundlaufzeit des Audiogeräts zurück, um den Wert `Feinabstimmung (Samples)` der Audio-Einstellungen und um den Latenzausgleich der Plugins. Schalte es aus, damit die Takes dort bleiben, wo sie aufgenommen wurden.

`Tools › Aufnahme abbrechen` verwirft, was der aktuelle Aufnahmedurchgang geschrieben hat (seine Noten, Automation und Audio-Takes), und schaltet die Aufnahme aus. Die Wiedergabe läuft weiter, und die scharfgeschalteten Inserts bleiben scharf.

## Aufnahme in Clip-Slots

Im [Clip-Start-Arbeitsablauf](/wiki/layouts/) können Takes wie in Ableton Live ins Clip-Raster statt in die Playlist gehen.

- Schalte eine Spur mit ihrer Aufnahme-Taste im Session-Mixer scharf. Ihre leeren Slots zeigen dann statt des Stopp-Quadrats eine runde Aufnahme-Taste. Klicke auf eine, um in diesen Slot aufzunehmen.
- `Session-Aufnahme` unter dem Raster nimmt die scharfgeschalteten Spuren in die gewählte Szene auf. Während ihre Clips spielen, werden ihnen neue Noten hinzugefügt (Overdub).
- `Feste Aufnahmelänge` im Menü eines leeren Slots beendet eine Aufnahme in einen Slot nach 1 oder mehr Takten, und der Clip spielt weiter. `Aus` nimmt auf, bis du stoppst.

## Loop-Aufnahme und Takes

Bei eingeschaltetem `Loop-Aufnahme` läuft die Aufnahme im Song-Modus über die Loop-Region im Loop, im Pattern-Modus über das Pattern. Ist es aus, läuft die Aufnahme einfach weiter.

Jeder Durchgang einer Audio-Loop-Aufnahme landet auf der nächsten freien Playlist-Spur, und die Spuren bilden eine Gruppe. Das entscheiden zwei Schalter im Menü `Aufnahme auf Festplatte` des Mixers, beide standardmäßig an wie in FL Studio: `Loop-Aufnahmen gruppieren` legt die späteren Durchgänge in die Gruppe des ersten, und `Playlist-Spuren automatisch benennen` gibt ihnen den Spurnamen und die Farbe des ersten Durchgangs. Sie gelten, solange `Audio-Clip automatisch erstellen` an ist. `Aufgenommene Noten mischen` entscheidet, was nach dem Stopp spielt: aus schaltet jeden Durchgang stumm, an spielt alle. Klicke mit rechts auf eine Spur der Gruppe und wähle `Comp aus diesen Takes erstellen`, um aus den Durchgängen einen Take zu bauen. `Nach der Loop-Aufnahme nur den letzten Durchgang abspielen` in den Aufnahmeoptionen geht zurück auf eine einzelne Spur.

## Klick und Einzähler

### Das Metronom

Der Metronom-Button in der Werkzeugleiste (oder `Ctrl+M`) klickt bei jedem Schlag, während der Song läuft. Der erste Schlag jedes Takts klingt zwei Halbtöne höher.

Klicke mit rechts auf den Button, um den Klang zu wählen: `Hi-Hat`, `Tick`, `Piep`, `Cowbell` oder `Puls`. Ist FL Studio installiert, werden dessen eigene Klick-Samples verwendet; sonst spielt LYNX SHARE Klänge mit gleicher Länge und Lautstärke. Die Lautstärke stellst du unter `Optionen › Metronom-Lautstärke` ein. Der Klick ist nie Teil eines Exports oder Bounces.

Um den Klick nur auf Kopfhörer oder über ein anderes Insert zu schicken, öffne `Optionen › Audioeinstellungen...` und stelle `Metronom-Spur` im Abschnitt Mixer ein. `---` ist der Master.

Im Clip-Start-Arbeitsablauf hat dasselbe Menü außerdem `Nur während der Aufnahme aktiv`.

Es gibt noch keinen Akzent pro Schlag und keine Unterteilungen.

### Der Einzähler

Ein Einzähler gibt dir Takte Klick, bevor die Aufnahme startet, damit du das Tempo spüren kannst.

1. Klicke auf den Einzähler-Button oder klicke mit rechts darauf und wähle `1 Takt`, `2 Takte` oder `4 Takte` (oder `Aus`). `Ctrl+P` wechselt zwischen aus und der zuletzt gewählten Länge.
2. Drücke Aufnahme, dann Wiedergabe.
3. Der Klick spielt während des Einzählers, auch wenn das Metronom aus ist, dann startet die Aufnahme genau auf dem nächsten Takt. Ein Einzähler von 1 Takt bei 120 BPM im 4/4-Takt sind vier Klicks und 2 Sekunden.

Die Länge des Einzählers ist samplegenau, und der Take wird exakt platziert, sodass das aufgenommene Audio auf dem Raster liegt.

### Der Einzähler-Fangbereich: ein bisschen zu früh spielen

Oft fängst du einen Hauch zu früh an. Bei eingeschaltetem Fangbereich wird eine Note, die kurz vor Schlag eins gespielt wird, auf Schlag eins verschoben, statt vor dem Songanfang zu landen. Noten, die während des Einzählers gespielt werden, gehen nicht verloren.

Klicke mit rechts auf den Aufnahme-Button und öffne `Kurz vor dem Start gespielte Noten kommen auf den Start`:

| Auswahl | Eine Note, die so lange vor dem Start liegt, wird darauf verschoben |
|---|---|
| `Aus (echte Zeit behalten)` | nichts wird verschoben |
| `1/32-Note` | eine 1/32-Note |
| `1/16-Note` | eine 1/16-Note (Standard) |
| `1/8-Note` | eine 1/8-Note |
| `1/4-Note` | eine Viertelnote |

Frühere Noten behalten ihren echten Platz. Im Song-Modus wird eine Note, die vor dem Songstart gespielt wird, verworfen. Im Pattern-Modus nimmt eine frühere Note ihren Platz im Pattern-Loop ein, als hätte das Pattern schon vorher gespielt. Eine Note, die du über den Start hinaus hältst, endet am Ende des Loops. Der Fangbereich gilt nur für Noten, nicht für Audio.

## Dich selbst hören beim Aufnehmen

Monitoring heißt, den Eingang (dein Mikrofon oder deine Gitarre) beim Spielen über Lautsprecher oder Kopfhörer zu hören. Nimm Kopfhörer, sonst hört das Mikrofon die Lautsprecher.

### Wähle, wann du es hörst

Jedes Mixer-Insert hat eine Monitor-Einstellung. Klicke mit rechts auf das Eingangsfeld des Inserts im [Mixer](/wiki/mixer/) und sieh unter `Externen Eingang abhören` nach:

| Modus | Du hörst den Eingang |
|---|---|
| `Aus` | nie |
| `Wenn aufnahmebereit` | solange das Insert scharf ist. Das ist der Standard für neue Inserts |
| `Auto (wenn aufnahmebereit, nicht während der Wiedergabe)` | wenn das Insert scharf ist und du aufnimmst oder gestoppt hast, aber nicht, während der Song ohne Aufnahme läuft |
| `An` | immer |

Der Befehl `Eingangsmonitoring ein/aus (gewähltes Mixer-Insert)` schaltet das gewählte Insert zwischen `An` und seinem früheren Modus um. Er hat standardmäßig keine Taste; weise eine in den [Tastenkürzel](/wiki/shortcuts/) zu oder starte ihn über die Befehlspalette. Ein Hinweis nennt dir den neuen Modus. Projekte, die gespeichert wurden, bevor `Wenn aufnahmebereit` der Standard wurde, behalten ihre `Auto`-Einstellung.

Hat der Master einen Eingang und ein Insert mit denselben Kanälen ebenfalls, würdest du den Eingang doppelt hören. LYNX SHARE warnt dich, wenn du das einrichtest.

### Die Verzögerung klein halten

Was du hörst, ist der Eingang, nachdem er durch die Effekte des Inserts gelaufen ist. Effekte, die Zeit zum Arbeiten brauchen (manche Kompressoren, linearphasige EQs, Plugins mit Look-ahead), fügen eine Verzögerung hinzu. Durch diese Verzögerung zu singen ist schwer.

Schalte `Niedrige Latenz bei der Aufnahme (umgeht Effekte, die auf scharfgeschalteten oder abgehörten Inserts Latenz hinzufügen)` ein. Es steht im Rechtsklick-Menü des Aufnahme-Buttons und im Insert-Menü des Mixers unter `Aufnahme auf Festplatte`. Standardmäßig ist es aus. Solange es an ist:

- Ein scharfes Insert oder eines mit Monitoring `An` überspringt die Effekte, die Latenz hinzufügen, sodass du deinen Eingang fast ohne Verzögerung hörst.
- Ein übersprungener Effekt zeigt ein gelbes Licht. Fahre mit der Maus darüber, und der Hinweis nennt dir, wie viele Millisekunden er hinzufügt.
- Die Effekte kommen zurück, wenn du das Insert nicht mehr scharf schaltest.

Das ändert, was du hörst, nicht, was aufgenommen wird. Wird der Take nach den Effekten abgegriffen (zum Beispiel `Nach den Effekten`), enthält er sie trotzdem.

Verkleinere außerdem die Puffergröße unter `Optionen › Audioeinstellungen...` so weit, wie dein Computer es zulässt; siehe [Audio einrichten](/wiki/audio-setup/). Der Low-Latency-Schalter von LYNX SHARE ist ein globaler Schalter, keine Markierung pro Spur wie in FL Studio.

## Punch- und Loop-Aufnahme

### Punch-in und -out: eine Phrase korrigieren

Mit Punching ersetzt du einen Teil eines Takes, ohne den Rest anzufassen. Du spielst den Song durch, und nur das Audio innerhalb eines Bereichs bleibt erhalten.

1. Setze die Loop-Region auf der [Playlist](/wiki/playlist/) über den Teil, den du neu aufnehmen willst.
2. Schalte im Rechtsklick-Menü des Aufnahme-Buttons `Audio: Punch-in/out im Loop-Bereich (spielt durch, behält nur den Bereich)` ein. Der Punch-Button der Werkzeugleiste macht dasselbe.
3. Optional: Stelle `Audio: Pre-Roll (spielt vor dem Punch-in oder der Startposition)` und `Audio: Post-Roll (spielt nach dem Punch-out, dann Stopp)` auf Off, 1, 2 oder 4 Takte. Mit dem Pre-Roll hörst du die Musik, bevor du einsetzt.
4. Schalte ein Insert scharf, dann drücke Aufnahme und Wiedergabe.

Der Song spielt bis zur Region. Der Audioclip, den du bekommst, ist genau die Region, kein Sample mehr, und die Aufnahme endet nach dem Post-Roll von selbst.

Die Punch-Punkte sind die Enden der Loop-Region; separate Punch-Marker gibt es noch nicht.

Punch- und Loop-Aufnahme funktionieren zusammen: Punche die Loop-Region und schalte `Loop-Aufnahme` ein, um mehrere Versuche an einer Phrase zu bekommen; siehe [Loop-Aufnahme und Takes](#loop-recording-and-takes). Der `Einzähler`-Schalter gilt ebenfalls; siehe [Klick und Einzähler](#click-and-count-in).

## Das gerade Gespielte einfangen

Du klimperst auf dem Keyboard, spielst etwas Großartiges und merkst, dass die Aufnahme aus war. `MIDI erfassen` holt es zurück. LYNX SHARE merkt sich die Noten, die du spielst, sodass sie nicht verloren sind.

Starte es über den Eintrag `MIDI einfangen: die eben ohne Aufnahme gespielten Noten ins Pattern` im Rechtsklick-Menü des Aufnahme-Buttons oder drücke `Ctrl+Shift+Alt+R`. Es funktioniert mit einem MIDI-Keyboard, der Computertastatur und der Touch-Tastatur.

### Wohin die Noten gehen

| Layout | Die Noten gehen in |
|---|---|
| Pattern- und Song-Modus | das aktuelle Pattern, dorthin, wo du sie gespielt hast |
| [Clip-Start-Arbeitsablauf](/wiki/layouts/) mit sichtbarem Clip-Raster | die scharfgeschaltete Spur (oder die gewählte Spur des Rasters, wenn keine scharf ist). Spielt diese Spur einen Clip, werden die Noten ihm hinzugefügt. Sonst startet ein neuer Clip im Slot der gewählten Szene und wird sofort gestartet |

Ein Hinweis nennt, wie viele Noten eingefangen wurden, oder `nothing to capture (play some notes first, without recording)`. Ein `Ctrl+Z` macht das ganze Einfangen rückgängig.

### Tempo im Clip-Raster

Steht der Transport still, wenn du im Clip-Raster einfängst, liest LYNX SHARE das Tempo aus der Phrase, die du gespielt hast, wie Ableton Live. Dafür braucht es mindestens drei Noten; bei weniger bleibt das Projekttempo. Im Pattern- und Song-Modus wird das Tempo nie geändert.

### Gut zu wissen

- `Automation aufnehmen` (im selben Menü) macht dasselbe für Regler- und Fader-Bewegungen, die du gerade gemacht hast: Sie werden zu Automation.

## Den besten Take comp'en

Comping heißt, aus mehreren Takes eine gute Darbietung zu bauen. Du singst eine Strophe viermal und behältst von jedem Durchgang die beste Zeile. LYNX SHARE macht das mit Take-Lanes, und das Ergebnis ist eine ganz normale Audiospur.

### Die Takes auf Lanes bekommen

Nimm mit eingeschaltetem `Loop-Aufnahme` auf (siehe [Loop-Aufnahme und Takes](#loop-recording-and-takes)). Jeder Durchgang landet auf einer eigenen Playlist-Spur, und die Spuren bilden eine Gruppe. Klicke mit rechts auf eine davon und wähle `Comp aus diesen Takes erstellen`.

Über der Gruppe erscheint eine neue Comp-Spur. Sie spielt zunächst den letzten Durchgang. Die Spuren der Gruppe werden zu Take-Lanes mit Namen wie `Vocal (take 1)`, `Vocal (take 2)` und sind stummgeschaltet: Nur die Comp-Spur spielt. Der Befehl ist ausgegraut, wenn die Gruppe kein Audio hat oder schon ein Comp besitzt.

### Stücke auswählen: zwei Wege

Nimm, was sich besser anfühlt. Beide tun dasselbe.

- **Wischen.** Ziehe über den Körper eines Clips auf einer Take-Lane, über den Teil, der dir gefällt. Der Bereich wird beim Ziehen angezeigt und geht beim Loslassen auf die Comp-Spur. Halte `Alt`, um ohne Einrasten zu ziehen. Die Ränder des Clips und `Ctrl` behalten ihre üblichen Aufgaben (Größe ändern, kopieren).
- **Auswählen, dann senden.** Mache eine Zeitauswahl auf der Playlist, klicke mit rechts auf die Take-Lane und wähle `Zeitauswahl in die Comp übernehmen`. Die gewählte Zeit geht ins Comp, egal auf welchen Clip welcher Lane du klickst.

Wischt du über einen Teil einer Lane, in dem dieser Take kein Audio hat, wird das Comp dort geleert. Jedes Wischen ist ein Undo-Schritt, sodass `Ctrl+Z` eine schlechte Wahl zurücknimmt.

### Klickfreie Übergänge

Wo das Comp von einem Take zum anderen wechselt, überlappen sich die beiden Stücke um 5 ms mit einem Crossfade mit gleicher Leistung (die beiden Pegel folgen einem Sinus und einem Kosinus), sodass es nicht klickt. Hat ein Take hinter dem Wechsel kein Audio mehr, wird die Blende passend gekürzt.

### Einen Take anhören

Jede Take-Lane hat links in ihrer Spurzeile einen kleinen Vorhör-Button. Klicke darauf, und diese Lane spielt statt des Comps. Klicke erneut, um zurückzukehren. Es wird immer nur eine Lane vorgehört, und nichts davon wird gespeichert.

### Abschließen

Bist du zufrieden, klicke mit rechts auf eine Spur der Gruppe und wähle `Comp zusammenführen (behält, was spielt, entfernt die Take-Spuren)`. Die Comp-Spur behält ihre Clips, und die Lanes verschwinden. Bis dahin kannst du es dir noch anders überlegen.

Die Comp-Stücke sind gewöhnliche Audioclips, sie werden also wie jeder andere Clip in `.lynx` und `.flp` gespeichert. Take-Lanes zurück in `.als` zu schreiben ist noch nicht umgesetzt, ein exportiertes Set enthält das Comp deshalb nur als Clips.

## Wo Aufnahmen gespeichert werden

- Ein gespeichertes Projekt behält seine Takes in `Audio/Recorded`, neben der Projektdatei.
- Ein ungespeichertes Projekt nimmt in `LYNX/Recordings` in deinem Musikordner auf.
- Takes sind WAV-Dateien mit der Samplerate des Audiogeräts, 16-Bit, 24-Bit oder 32-Bit Float. Das Format (`Dateiformat`) und die Namen der Takes legst du unter `Aufnahme` in `Optionen › Audioeinstellungen...` fest.
- `Aufnahmeordner öffnen` steht im Rechtsklick-Menü des Aufnahme-Buttons. `Datei › Unbenutzte Aufnahmen löschen und speichern...` entfernt Takes, die das Projekt nicht mehr nutzt.

## Gut zu wissen

- Ein scharfgeschaltetes Insert ohne Eingang nimmt nichts auf. LYNX SHARE sagt es dir und zeigt auf das Eingangsfeld.
- Die Aufnahme startet nicht, wenn auf dem Laufwerk weniger als 30 Sekunden Platz sind, und warnt unter 10 Minuten.
- `Optionen › Eingangsaudio aufnehmen` nimmt die ersten beiden Eingangskanäle in einem neuen Insert auf, wenn nichts scharfgeschaltet ist.
- Unter macOS fragt das System beim ersten Aufnehmen nach dem Zugriff auf das Mikrofon.
- Wenn LYNX SHARE während der Aufnahme geschlossen wird, bietet der nächste Start an, die geretteten Takes in die Playlist zu legen.

## Siehe auch

- [Audio einrichten](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Automation](/wiki/automation/)
- [MIDI-Controller](/wiki/midi-controllers/)
- [Fehlerbehebung](/wiki/troubleshooting/)
- [Einen Hardware-Synth spielen](/wiki/hardware-synth/)
- [Performance-Tipps](/wiki/performance-tips/)
