---
source: 9984128a33
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Jeder Kanal im [Channel Rack](/wiki/channel-rack/) hat ein Einstellungsfenster. Eine Leiste oben enthält die eigenen Regler des Kanals. Die Tabs links in der Leiste wählen eine Seite: die Seite des Instruments, `Hüllkurven-/Instrumenteinstellungen` für den Sampler und den Synth, und `Verschiedene Funktionen`, die Schraubenschlüssel-Seite. Jeder Kanal hat ein Fenster. Sein Titel ist der Name des Kanals, dahinter in Klammern sein Mixer-Insert.

## Öffnen

- Klicke im Channel Rack auf den Namensbutton des Kanals. Ein weiterer Klick schließt das Fenster.
- Klicke mit rechts auf den Namen des Kanals. Ein Sampler-Kanal hat `Sampler-Einstellungen (Tonhöhe, Hüllkurve, rückwärts)...`, der Synth hat `Synth-Einstellungen (Oszillatoren, Hüllkurve, Filter)...`, und andere Kanäle mit Fenster haben `Kanaleinstellungen...`.
- `Verschiedene Funktionen (Polyphonie, Cut-Gruppen, Arpeggiator)...` im selben Menü öffnet das Fenster auf seiner Seite `Verschiedene Funktionen`. Das geht bei jedem Kanal.
- Ziehe ein Sample auf das Rack: Das Fenster des neuen Kanals öffnet sich. Halte beim Ablegen `Alt` gedrückt, damit es geschlossen bleibt.

Ein Kanal mit gehostetem Plugin öffnet stattdessen das eigene Fenster des Plugins. Bei so einem Kanal öffnet `Verschiedene Funktionen...` ein Fenster nur mit der Seite `Verschiedene Funktionen`.

`Ansicht › Alle Kanaleditoren ausrichten` (`Shift+F12`) verschiebt jedes offene Kanalfenster an die Stelle des fokussierten. In den Layouts Clip-Launch und Simple steht der Eintrag unter `Ansicht › Fenster und Werkzeuge`.

## Die Kopfleiste

| Element | Was es tut |
|---|---|
| `AN` | Kanal ein oder aus (Mute) |
| `PAN` | Das Panorama des Kanals |
| `VOL` | Die Lautstärke des Kanals |
| `PITCH` | Stimmt den Kanal innerhalb des Bereichs, den RANGE festlegt. Der Wert wird in Cent angezeigt |
| `RANGE` | Wie viele Halbtöne der PITCH-Regler in jede Richtung reicht, 0 bis 48. Standard ist 2 |
| `TRACK` | Das Mixer-Insert, über das der Kanal spielt. Ziehe daran oder nutze das Mausrad, um ein anderes zu wählen. Doppelklick zeigt dieses Insert im [Mixer](/wiki/mixer/). Sein Rechtsklick-Menü hat `Freiem Mixer-Insert zuweisen` |

Klicke mit rechts auf einen Regler für sein Wertemenü. PAN, VOL und PITCH lassen sich automatisieren. Halte die Maus über einen Tab, um seinen Namen zu sehen.

## Die Titelleiste des Fensters

Ist das Fenster im Hauptfenster angedockt, hat seine Titelleiste weitere Buttons:

| Element | Was es tut |
|---|---|
| ▸ (`Plugin-Menü`) | Das Menü des Kanals: `Piano Roll`, `Ersetzen`, `Löschen...`, die Presets, `Umbenennen, Farbe und Symbol...`, `Farbe ändern...`, `Zufällige Farbe`, `Skalierung` und `Abgelöst`. Was das Fenster nicht kann, ist ausgegraut. Seine Spalte `Kanal` hat `Kanalzustand speichern unter...`, `Kanalzustände durchsuchen` und `Zu freiem Mixer-Insert leiten` (`Ctrl+L`) |
| Zahnrad (`Kopfzeile ein-/ausblenden`) | Blendet die Kopfleiste aus oder ein. Das Fenster jedes Kanals merkt sich die Wahl |
| `-` (`Auf Titelleiste reduzieren`) | Verkleinert das Fenster auf seine Titelleiste. Ein weiterer Klick zeigt wieder das ganze Fenster. Beim nächsten Mal öffnet sich das Fenster genauso |
| Presetname und Pfeile | Werden bei Instrumenten mit Presets gezeigt. Klicke auf den Namen für die Liste oder schalte mit den Pfeilen weiter |

Klicke mit rechts auf die Titelleiste, um den Kanal umzubenennen. `Skalierung` legt die Größe des Fensters fest: `Host` oder ein Prozentwert. Die Größe wird mit dem Projekt gespeichert.

`Abgelöst` zeigt, ob das Fenster frei schwebt statt angedockt zu sein. Das legt `Alle neuen Plugins ablösen` in den [Settings](/wiki/settings/) fest.

## Die Seiten

| Tab | Gezeigt bei | Was er enthält |
|---|---|---|
| `Sample-Einstellungen` | Sampler-Kanälen und Audioclip-Kanälen | Das Sample und wie es abgespielt wird (siehe unten) |
| `Plugin-Editor` | Anderen eingebauten Instrumenten | Die eigenen Einstellungen des Instruments |
| `Hüllkurven-/Instrumenteinstellungen` | Dem Sampler und dem Synth | Die Filter- und Tonhöhen-Hüllkurven und die LFOs |
| `Plugin-Optionen` | Fruity Slicer und einigen anderen FL-Engines, anstelle von `Hüllkurven-/Instrumenteinstellungen` | Die Hüllkurven und LFOs der Stimme (Panning, Volume, Mod X, Mod Y, Pitch) und ihr Filter |
| `Modulationsmatrix` | Braid | Welche Hüllkurve, welcher LFO oder welche MIDI-Quelle welchen Regler von Braid bewegt, und wie stark |
| `Verschiedene Funktionen` | Jedem Kanal | Pegel, Polyphonie, Zeit, Tracking, Cut-Gruppen, Arpeggiator, Echo-Delay |

Das Fenster des Samplers behält auf allen Tabs dieselbe Größe. Andere Fenster übernehmen die Größe des Tabs, den sie zeigen.

## Die Seite Sample

| Element | Was es tut |
|---|---|
| Zeile `Datei` | Der Load-Button (`Sample-Datei laden... / Sample-Verlauf`), `Sample im Browser finden` und `Sample entfernen` |
| `Inhalt` | Die Ladeoptionen von FL, für FL-Projekte beibehalten, und der `Declick-Modus` |
| `Wiedergabe` | `Startversatz`, der Loop-`Start` und -`End`, `Loop-Punkte verwenden` und `Ping-Pong-Loop` |
| `Time-Stretching` | `Tonhöhe`, `Mul`, `Zeit` und das Feld `Modus`. Siehe [Stretch- und Warp-Modi](/wiki/stretch-and-warp-modes/) |
| `Vorberechnete Effekte` | `DC-Offset entfernen`, `Normalisieren`, `Rückwärts`, `Polarität umkehren`, `Stereo-Überblendung`, `Stereo tauschen` und die Regler `Smp-Start`, `Länge`, `In`, `Out`, `Crossfade` und `Zuschneiden` |
| Wellenform | Klicke darauf, um das Sample anzuhören. Das Mausrad zoomt. Ziehe den Startmarker und die Loop-Linien. Das Rechtsklick-Menü hat `Neu laden`, `Speichern unter...`, `Datei finden` und `Im Audio-Editor bearbeiten` |

Ein Sample aus dem [Browser](/wiki/browser/) auf die Wellenform zu ziehen ersetzt das Sample des Kanals.

### LYNX-Extras

Unter der Wellenform enthält die Gruppe `LYNX-Extras` die Sampler-Regler, für die die Seite von FL Studio keinen Platz hat: `Gain`, `Attack`, `Decay`, `Sustain`, `Release`, `Cutoff`, `Resonanz`, den Filtertyp (`Tiefpass`, `Bandpass`, `Hochpass`, `Notch`), `Schneidet sich selbst` (eine neue Note schneidet die vorherige ab, gut für Hi-Hats und 808s), `Porta` und `Modulation (Hüllkurven und LFOs)...`.

Der Kanal eines Audioclips hat keine Gruppe `Wiedergabe` und keine LYNX-Extras, weil ein Playlist-Clip sein ganzes Sample abspielt.

## Die Seite Misc

| Bereich | Was er enthält |
|---|---|
| `Pegelanpassung` | Offsets zusätzlich zu den Werten der Kopfleiste: `Pan`, `Vol`, `Mod X`, `Mod Y` |
| `Polyphonie` | `Max` (die meisten Noten gleichzeitig), `Slide` (die Gleitzeit), `Porta` und `Mono` |
| `Zeit` | `Gate` (lange Noten werden auf diese Länge gekürzt), `Shift` (verzögert die Noten, bis zu einem Step), `Swing` und `Volles Porta` |
| `Tracking` | `Vol` oder `Tonart`, dann `Pan`, `Mod X`, `Mod Y` und `Mitten`: wie die Velocity oder die Taste der Note diese bewegt |
| `Gruppe` | Zwei Zahlenfelder, `Cut` (die Gruppe, die dieser Kanal abschneidet) und `Von` (die Gruppe, die diesen Kanal abschneidet), und `Selbst-Cut`. Eine Note dieses Kanals stoppt die Kanäle, deren Feld `Von` die Gruppe aus seinem Feld `Cut` enthält. `Selbst-Cut` ist derselbe Schalter wie `Schneidet sich selbst` auf der Seite Sample |
| `Arpeggiator` | Sechs Richtungsknöpfe im Titel des Abschnitts (`Aus`, `Up`, `Down`, `Auf und ab`, `Auf und ab (mit Wiederholung)`, `Zufällig`), die Regler `Zeit` (Step-Zeit) und `Gate`, die Zahlenfelder `Bereich` und `Wiederholen`, `Slide` und die Liste `Akkord` |
| `Echo-Delay / Fat-Modus` | `Feed`, `Pan`, `Mod X`, `Mod Y`, `Tonhöhe`, `Zeit`, `Echos`, `Ping-Pong` und `Fat-Modus` |
| `Grundton` | `Reset` (auf C5), `Haupt-Tonhöhe aktivieren`, `Zur Taste addieren`, der Schieberegler `Fein` (von der Mitte aus) und eine Tastatur zur Wahl der Grundnote |

## Siehe auch

- [Channel Rack](/wiki/channel-rack/)
- [Stretch- und Warp-Modi](/wiki/stretch-and-warp-modes/)
- [Audio-Editor](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
