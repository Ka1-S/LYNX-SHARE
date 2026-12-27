---
source: a2d7cec7b3
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Das Piano Roll](/assets/img/pianoroll.webp)

Das Piano Roll zeigt die Noten eines Kanals im aktuellen Pattern, mit einer Klaviatur links und einer Spur für Werte pro Note unten. Mit `F7` zeigst du es an oder blendest es aus, oder du wählst `Piano Roll` im Menü eines Kanals im [Channel Rack](/wiki/channel-rack/).

Das Kanalfeld in der Werkzeugleiste wählt, welchen Kanal du bearbeitest. Kanäle mit Noten in diesem Pattern sind markiert. Das Mausrad über dem Feld schaltet durch die Kanäle mit Noten, `Ctrl`+Mausrad durch alle.

## Ein paar Noten schreiben

1. Klicke im Channel Rack mit rechts auf den Namen eines Kanals und wähle `Piano Roll`.
2. Drücke `P` für den Stift.
3. Klicke ins Raster, um eine Note zu setzen. Halte die Taste gedrückt und ziehe, um sie zu positionieren.
4. Ziehe das Ende der Note, um sie länger oder kürzer zu machen.
5. Klicke mit rechts auf eine Note, um sie zu löschen.
6. Drücke `Space`, um das Pattern zu hören.

## Werkzeuge

![Die Werkzeugleiste des Piano Roll mit Kanalfeld, Werkzeugen und Rasterfeld](/assets/img/wiki/pianoroll-tools.webp)

Jedes Werkzeug hat eine Buchstabentaste. Die Buchstaben funktionieren, solange das Tastatur-Klavier (`Ctrl+T`) aus ist.

| Werkzeug | Taste | Was es tut |
|---|---|---|
| Stift | `P` | Klick setzt eine Note, Ziehen positioniert sie |
| Pinsel | `B` | Ziehen malt eine Reihe von Noten. Mit `Shift` eine nach der anderen |
| Drum-Pinsel | `N` | Ein Schlag pro Rasterzelle auf der Taste unter der Maus |
| Radierer | `D` | Klicken oder Ziehen löscht |
| Stumm | `T` | Klicken oder Ziehen schaltet Noten stumm oder hebt es auf |
| Messer | `C` | Eine Linie ziehen schneidet quer durch Noten, ein Klick schneidet an diesem Punkt |
| Lasso | `E` | Ziehen zeichnet einen Auswahlrahmen. `Shift` fügt hinzu, oder nimmt heraus, wenn die erste Note, die er trifft, gewählt ist |
| Zoom | `Z` | Klick zoomt hinein, einen Bereich ziehen zoomt darauf, Rechtsklick zoomt heraus |
| Abhören | `Y` | Klicken oder Ziehen spielt die Noten unter dem Cursor |

## Mit Noten arbeiten

- Ziehe eine Note, um sie zu verschieben. `Shift`+Ziehen macht eine Kopie.
- Ziehe das Ende einer Note, um ihre Größe zu ändern. Auch der Anfang lässt sich ziehen, wobei das Ende an seinem Platz bleibt.
- Rechtsklick löscht eine Note, in jedem Werkzeug.
- Doppelklicke eine Note, um ihre Eigenschaften zu öffnen.
- `Alt`+Mausrad über einer Note ändert ihre Velocity.
- `Ctrl`+Ziehen wählt aus. `Ctrl`+Klick wählt eine Note allein aus, und `Ctrl+Shift`+Klick fügt sie zur Auswahl hinzu oder nimmt sie heraus, wie in FL Studio 2026.
- Mit `Shift wählt auch mit dem Zeichenwerkzeug aus und fügt nur hinzu (LYNX)` im View-Menü (standardmäßig aus) zeichnet `Shift`+Ziehen mit dem Stift einen Auswahlrahmen, und `Shift`+Klick wählt eine Note aus.
- Halte beim Ziehen `Alt`, um das Raster zu ignorieren. `Backspace` schaltet das Raster aus und ein.
- Sind mehrere Noten gewählt, dehnt oder staucht der Stretch-Griff sie in der Zeit.

## Klaviatur und Lineal

Klicke auf eine Taste der Klaviatur, um sie zu hören. Weiter rechts auf der Taste ist lauter. `Ctrl`+Klick auf eine Taste wählt ihre Noten. Mit der mittleren Taste auf der Klaviatur ziehen macht die Tasten höher oder niedriger. Das tut auch das vertikale Zoomrad, das kleine Quadrat am Ende der Zeit-Bildlaufleiste: Ziehe es nach oben oder unten oder nutze das Mausrad darüber.

`Ansicht › Klaviatur-Stil` im Menü des Piano Roll wählt zwischen `Flache Tasten` und `Klaviertasten (Linien zwischen den weißen Tasten)`, was eine herkömmliche Klaviatur zeichnet.

Klicke auf das Lineal, um die Position zu setzen. `Ctrl`+Ziehen, Ziehen mit rechts oder Doppelklick-Ziehen auf dem Lineal wählt die Noten in einem Zeitbereich. `Shift`+Ziehen verschiebt den Bereich, und Ziehen mit rechts verschiebt, wenn es dort schon einen Bereich gibt, dessen nähere Kante. `Ctrl`+Mausrad zoomt und `Shift`+Mausrad scrollt.

## Werkzeugleiste

| Einstellung | Was sie tut |
|---|---|
| Raster | „Main“ folgt dem Raster der Haupt-Werkzeugleiste, oder du wählst eines für dieses Fenster. |
| Akkord | Ein Klick erzeugt den gewählten Akkord, mit der angeklickten Note als Grundton. `Shift+N` geht zurück zu einzelnen Noten. Dieselbe Liste ist `Akkord-Stempel` im Menü des Piano Roll. |
| Skala | Hebt die Noten einer Skala hervor. Ein eigener Button rastet neue und verschobene Noten sowie eingehendes MIDI auf die gewählte Skala ein. Verschobene Noten bewegen sich dann in Skalenschritten, sodass ein Akkord in der Skala bleibt, und `Shift+Up` und `Shift+Down` bewegen um einen Skalenschritt. |
| Slide (`S`) | Neue Noten sind Slide-Noten. Die gerade klingenden Noten derselben Farbe gleiten zu ihnen (808-Glide). Ein gehostetes Plugin hat nur ein Pitch-Rad, deshalb biegt sich dort jede klingende Note mit. |
| Ghost-Notes (`Alt+V`) | Zeigt die Noten der anderen Kanäle hinter deinen. |
| Notenfarbe | Neue Noten bekommen diese Farbe. Es gibt 16. |
| Folgen | Die Ansicht scrollt mit dem Abspielcursor, während das Pattern spielt. |
| Spurfeld | Wählt, was die untere Spur bearbeitet: Velocity, Pan, Fine pitch, Release, Mod X, Mod Y, Chance oder Velocity range. |

## Step Edit: Noten einzeln eingeben

Mit Step Edit schreibst du eine Linie Note für Note von einem MIDI-Keyboard, ohne Druck auf dein Timing. Das eignet sich gut für Basslinien und Akkorde.

1. Wähle einen Kanal und das Pattern, in das du schreiben willst.
2. Schalte `Schritteingabe` ein, mit `Ctrl+E`, dem Button der Werkzeugleiste oder dem Rechtsklickmenü des Aufnahme-Buttons. Der Transport muss gestoppt sein.
3. Spiele eine Taste. Die Note wird an der Position geschrieben, einen Step lang.
4. Lass die Taste los. Die Position rückt um einen Step weiter, und der Abspielcursor im Piano Roll zeigt, wohin die nächste Note kommt.

Für einen Akkord halte die Tasten zusammen gedrückt. Alle landen auf demselben Step, und die Position rückt weiter, sobald jede Taste losgelassen ist.

Spielst du dieselbe Taste auf demselben Step noch einmal, ersetzt sie die Note, eine falsche Note ist also leicht korrigiert. Während der Song spielt, tritt Step Edit beiseite, und die normale Aufnahme übernimmt.

### Wie lang ist ein Step?

Ein Step ist das Haupt-Raster der Werkzeugleiste, wie in FL Studio. Wähle `1/16`, dann ist jede Note eine Sechzehntel lang, und die Position rückt jeweils eine Sechzehntel weiter. Hat das Haupt-Raster keine eigene Größe (zum Beispiel keines), gilt stattdessen das Raster des Piano Roll.

### Was es noch nicht gibt

- Du kannst keine Pause eingeben. Die Numpad-Tasten von FL Studio, die einen Step überspringen oder einen zurückgehen, gibt es in LYNX SHARE noch nicht. Für eine Lücke schalte Step Edit aus, klicke aufs Lineal, um die Position zu verschieben, und schalte es wieder ein.
- Es gibt keine Tasten für Notenlänge oder Bindebögen. Ändere die Länge einer Note danach im Piano Roll.

Siehe auch [Noten aufnehmen](/wiki/recording/#recording-notes).

## Chance und Velocity-Bereich

Jede Note hat eine Chance und einen Velocity-Bereich. Die Chance gibt an, wie wahrscheinlich die Note bei jedem Durchlauf spielt. Der Velocity-Bereich lässt ihre Velocity zwischen der Velocity der Note und dieser Velocity plus dem Bereich schwanken. Wähle `Wahrscheinlichkeit` oder `Velocity-Bereich (LYNX)` im Spurfeld, um sie zu bearbeiten. `Tools › Wahrscheinlichkeit (LYNX)` im Menü des Piano Roll gruppiert die gewählten Noten so, dass entweder alle oder nur eine von ihnen spielt, und hat `Wahrscheinlichkeit und Velocity-Bereich zurücksetzen`.

## Notenwerkzeuge

Das Menü `Tools` des Piano Roll öffnet die Notenwerkzeuge von FL Studio als Dialoge. Sie wirken auf die gewählten Noten oder, wenn keine gewählt ist, auf alle Noten. Einige davon:

| Werkzeug | Taste | Was es tut |
|---|---|---|
| Limit | `Alt+K` | Verschiebt Noten oktavweise in einen Tastenbereich und begrenzt sie dann. Unter `Tonart- / Skalenbeschränkung` hält es Noten auf einer Grundtaste und einem der Akkorde oder Skalen von FL Studio, mit `Raster` auf `Darüber`, `Darunter` oder `Abwechselnd`. `Nach oben / unten umbrechen` und `Transponieren` legen fest, wohin Noten außerhalb des Bereichs gehen |
| Flip | `Alt+Y` | `Horizontal spiegeln` spiegelt die Noten in der Zeit. Mit `Startzeiten beibehalten`, anfangs an, werden die Startzeiten gespiegelt, und die Noten behalten ihre Längen. `Vertikal spiegeln` spiegelt die Tasten um die Mitte ihres Bereichs |
| Randomize | `Alt+R` | Zufällige Änderungen an Velocity, Pan, Feintonhöhe, Timing und Länge sowie an Mod X, Mod Y und Release |
| Scale levels | `Alt+X` | Skaliert einen Notenwert vom Anfang bis zum Ende der Auswahl, mit `Versatz`, `Mitte` (der Wert, um den skaliert wird) und `Spannung` |
| LFO | `Alt+O` | Schreibt eine LFO-Form in einen Notenwert. Klicke mit rechts auf einen `Periode`-Slider für eine Liste von 1 Step bis 512 Steps |

![Der Chopper des Piano Roll: ein Chop-Muster, Time mul und die Werte, die er den neuen Noten gibt](/assets/img/wiki/chopper.webp)

## Akkorde

- **Akkordstempel.** Das Feld `Akkord-Stempel` in der Werkzeugleiste wählt einen Akkord. Jeder Klick mit dem Stift schreibt dann den ganzen Akkord auf die angeklickte Taste. `Akkordstempel: Die angeklickte Taste ist die oberste Note` im Menü der Piano Roll baut ihn stattdessen nach unten. `Shift+N` schaltet zurück auf einzelne Noten.
- **Akkordhelfer (LYNX).** Wähle einen Akkord aus und dann `Tools › Akkordhelfer...` im Menü der Piano Roll. Das Fenster zeigt die Tonart, die der Akkord nahelegt, die verwandten Tonarten und die Akkorde, die sie ausleihen, von üblich bis ungewöhnlich. Zeige auf einen Akkord, um den Wechsel zu hören, und klicke ihn an, um ihn hinter der Auswahl einzufügen.
- **Akkordspur (LYNX).** `Chord lane (LYNX)` im Menü `Ansicht` der Playlist zeigt die Akkorde des Songs über den Spuren. Doppelklicke auf die Spur, um einen Akkord hinzuzufügen, oder klicke mit rechts für `Akkorde aus den Noten erkennen` und `Akkorde aus dem ausgewählten Audioclip erkennen`. Auch das Menü eines Audio-Clips hat `Akkorde in die Akkordspur erkennen`.

## MIDI-Tools und Skripte

`Tools › MIDI-Werkzeuge...` im Menü des Piano Roll öffnet ein Panel mit Arpeggiate, Chop, Connect, Ornament, Quantize, Recombine, Span, Strum, Time Warp und Velocity Shaper.

Die Spalte `Skripte` im Menü `Tools` listet Piano-Roll-Skripte auf: die eigenen von LYNX SHARE und `.pyscript`-Dateien, darunter die in den Skriptordnern von FL Studio, falls FL Studio installiert ist. `Skriptordner öffnen...` öffnet den Ordner für deine eigenen Skripte, und `Letztes Skript erneut ausführen` wiederholt das letzte.

## Tasten

| Befehl | Taste | Was er tut |
|---|---|---|
| Alles auswählen | `Ctrl+A` | Wählt jede Note |
| Auswahl aufheben | `Ctrl+D` oder `Esc` | Hebt die Auswahl auf |
| Kopieren, Ausschneiden, Einfügen | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Kopiert, schneidet aus oder fügt Noten ein |
| Duplizieren | `Ctrl+B` | Dupliziert die Auswahl |
| Löschen | `Del` | Löscht die Auswahl |
| Transponieren | `Shift+Up` / `Shift+Down` | Verschiebt die Auswahl um einen Halbton |
| Oktave transponieren | `Ctrl+Up` / `Ctrl+Down` | Verschiebt die Auswahl um eine Oktave |
| Verschieben | `Shift+Left` / `Shift+Right` | Verschiebt die Auswahl um einen Rasterschritt |
| Scrollen | `Up` / `Down` / `Left` / `Right` | Scrollt die Ansicht. Mit dem LYNX-Extra `Pfeiltasten verschieben die Auswahl ohne Umschalt (LYNX)` und im Clip-Launch- und Simple-Layout verschieben sie die Auswahl |
| Schnell quantisieren | `Ctrl+Q` (`⌥⌘Q` unter macOS) | Quantisiert Anfänge und Längen |
| Starts quantisieren | `Shift+Q` | Quantisiert nur die Anfänge |
| Zerhacken | `Ctrl+U` | Zerhackt die Noten am Raster |
| Verbinden | `Ctrl+G` | Verbindet sich berührende Noten |
| Legato | `Ctrl+L` | Lässt jede Note bis zur nächsten dauern |
| Stumm, Stummschaltung aufheben | `Alt+M` / `Shift+Alt+M` | Schaltet die Auswahl stumm oder hebt es auf |
| MIDI importieren | `Ctrl+M` | Importiert eine MIDI-Datei in diesen Kanal |
| MIDI exportieren | `Ctrl+Shift+M` | Exportiert das Pattern als MIDI-Datei |
| Zoom | `PageUp` / `PageDown` | Zoomt hinein oder heraus |

Die Notenwerkzeuge (Arpeggiate, Strum, Flip, Randomize, Quantize, Chop und andere) öffnen Dialoge. Ihre Tasten stehen auf der Seite [Tastenkürzel](/wiki/shortcuts/).

## Gut zu wissen

- Das Piano Roll zeigt einen Kanal in einem Pattern. Wechselst du das aktuelle Pattern, zeigt es dessen Noten.
- Die Werkzeugbuchstaben tun nichts, solange das Tastatur-Klavier (`Ctrl+T`) an ist.
- Rechtsklick löscht mit jedem Werkzeug, du musst also für eine Note nicht zum Radierer wechseln.
- `S` ist hier der Slide-Schalter. In der Playlist ist derselbe Buchstabe das Slip-Werkzeug.
- Noten, die keine einfachen Steps sind (andere Tonhöhen, längere Noten, Slides), lassen die Zeile des Kanals im Channel Rack eine Miniatur statt Step-Buttons zeigen.

## Siehe auch

- [Channel Rack](/wiki/channel-rack/)
- [Playlist](/wiki/playlist/)
- [Tastenkürzel](/wiki/shortcuts/)
- [Dateiformate](/wiki/file-formats/)
