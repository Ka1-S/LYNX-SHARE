---
source: d6e920a0fe
review: export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
![Das Export-Fenster mit gewähltem WAV: Bereich, Ausklang und Dateien links, Format rechts, Mix-Optionen darunter](/assets/img/wiki/export.webp)

Alles, was LYNX SHARE verlässt, läuft über `Datei › Exportieren`. Die Audioformate (WAV, MP3, OGG, FLAC, AIFF und M4A) teilen sich ein Export-Fenster. MIDI, FL-Studio-Projekte, Ableton-Live-Sets, DAWproject-Dateien und gezippte Projekte haben eigene Einträge im selben Menü. Das Format `MID` im Exportfenster schreibt die Noten als MIDI-Datei, allein oder neben dem Audio (`Auch speichern`), und `Datei › Exportieren › MIDI-Datei...` öffnet das Fenster mit `MID` gewählt.

## Den Song als WAV exportieren

1. Wähle `Datei › Exportieren › Wave-Datei...`.
2. Lass `Bereich` auf `Song (Playlist)` und `Dateien` auf `Eine Datei (der Mix)`.
3. Wähle eine `Bittiefe`: 16 bits, 24 bits oder 32 bits (float).
4. Setze `Ausklang` auf `Rest ausklingen lassen`, damit Hall und Release nach dem letzten Takt ausklingen.
5. Klicke auf `Exportieren...`, wähle Namen und Ordner und warte auf das Rendern.
6. Ist es fertig, meldet LYNX SHARE, wohin die Datei gegangen ist, und ihren Spitzenpegel.

`Ctrl+R` öffnet das Fenster mit dem Format, das du zuletzt exportiert hast. `Ctrl+Shift+R` öffnet es auf MP3.

## Was gerendert wird

| Einstellung | Was sie tut |
|---|---|
| `Bereich` | `Song (Playlist)`, `Aktuelles Pattern` oder `Playlist-Auswahl` |
| `Wiedergabe` | Wie oft der Bereich in der Datei abgespielt wird, von `Einmal` bis 16-mal |
| `Ausklang` | `Rest abschneiden` hört genau am Ende auf. `Rest ausklingen lassen` lässt den Klang ausklingen. `Rest umbrechen` mischt den Ausklang an den Anfang, für Loops |
| `Max. Ausklang` | 3, 6, 12 oder 30 Sekunden. Der Ausklang endet früher, wenn der Klang verklungen ist |
| `Dateien` | Eine Datei oder Stems (siehe unten) |

## Ausgabeformat

Die Buttons wählen das Format. M4A wird nur angeboten, wo das System einen AAC-Encoder hat: unter Windows und macOS, nicht unter Linux. `Auch speichern` schreibt aus demselben Render weitere Formate, mit demselben Namen.

| Format | Optionen |
|---|---|
| WAV | `Bittiefe`: 16 bits, 24 bits oder 32 bits (float). `Dither`: `Aus`, `TPDF` oder `TPDF + Noise-Shaping` |
| MP3 | `Bitrate`, konstant |
| OGG | Bitrate |
| FLAC | `Bittiefe`, `Kompression` von `0 (am schnellsten)` bis `8 (am kleinsten)`, `Dither`. Auf jeder Stufe verlustfrei |
| AIFF | `Bittiefe`: 16 Bit oder 24 Bit. `Dither` |
| M4A | `Bitrate`: 96, 128, 160 oder 192 kbps. AAC, geschrieben vom Encoder des Systems |

`Samplerate` und `Kanäle` gelten für jedes Format. `Kanäle` ist `Stereo`, `Mono (beide Seiten gemischt)`, `Mono (nur links)` oder `Mono (nur rechts)`.

## Mix-Optionen

| Einstellung | Was sie tut |
|---|---|
| `Normalisieren (Peak auf 0 dB)` | Hebt oder senkt die ganze Datei so, dass ihre lauteste Spitze Vollaussteuerung erreicht |
| `Master-Effekte` | Aus: Die Effekte des Master-Inserts werden umgangen |
| `Insert-Effekte` | Aus: Die Effekte der anderen Inserts werden umgangen |
| `HQ für alle Plugins` | Plugins nutzen ihre Render-Qualität. Aus: Der Export nutzt die Wiedergabequalität |
| `Plugin-Aufwärmen` | Plugins von Drittanbietern verarbeiten einen Moment Stille, bevor der Export startet |
| `Maximale Polyphonie deaktivieren` | Hebt das Stimmenlimit der Kanäle auf, damit keine Note abgeschnitten wird |
| `Stille des Latenzausgleichs entfernen` | Entfernt die Stille, die der Latenzausgleich der Plugins am Anfang erzeugt |
| `Tempoinformation`, `Loop-Marker`, `Playlist-Marker` | Nur WAV: speichern das Tempo, den Loop und die Marker der Playlist in der Datei |
| `Datei(en) nach Abschluss anzeigen` | Öffnet den Dateimanager beim Ergebnis |

## Exportqualität: was anders klingen kann als die Wiedergabe

Ein Export rendert schneller als in Echtzeit, und mit eingeschaltetem `HQ für alle Plugins` (Standard) wechseln einige eingebaute Plugins in einen feineren Render-Modus, wie in FL Studio. Die Datei kann sich dann etwas von dem unterscheiden, was du beim Abspielen gehört hast. Diese ändern sich:

| Plugin | Im Export |
|---|---|
| Sampler, Audioclips, Slicex | 32-Punkt-Sinc-Interpolation statt der Einstellung `Resampling-Qualität` (standardmäßig 24 Punkte) |
| Sytrus (auch in Vocodex) | Das Render-Oversampling des Patches und feinere Tabellen: Die meisten Patches laufen 8-fach überabgetastet |
| 3x Osc | Der HQ-Render von FL Studio: Anti-Aliasing-Oszillatoren rendern mehrere phasenversetzte Kopien |
| Fruity Granulizer | 32-Punkt-Sinc statt 24 Punkte |
| Wave Traveller | Ein Sinc mit 256 Taps statt einer 6-Punkt-Kurve |
| Ogun | Qualität 4, egal worauf der Patch steht |
| Love Philter | Zweifach überabgetastet, mit feineren Schritten |
| Fast Dist, die Verzerrung von Fruit Kick, Fruity WaveShaper | Die interpolierende Shaper-Kurve; der HQ-Schalter von WaveShaper wird eingeschaltet |

Mit ausgeschaltetem `HQ für alle Plugins` nutzt der Export bei all diesen die Wiedergabequalität, sodass die Datei dem Gehörten entspricht. Ein Echtzeit-Export (über Hardware) spielt immer in Wiedergabequalität.

Manches ändert sich bei jedem Export, egal was `HQ für alle Plugins` sagt:

- Sawer, SimSynth, Drumaxx und PoiZone rendern in den eigenen Schritten von FL Studio, je ein Tick der PPQ des Projekts, wie der Render von FL Studio. Beim Spielen folgen sie dem Audiopuffer.
- LYNX SoundFont und der Ton des Videos warten, bis ihre Dateien fertig geladen sind, damit am Anfang nichts fehlt.
- Sampler, die beim Dehnen ihre Tonhöhe halten, bekommen für alle Stimmen gleichzeitig einen Pitch-Shifter, damit keine Note zu spät beginnt.

## Dither

`Dither` fügt ein winziges Rauschen hinzu, bevor die Samples auf 16 oder 24 Bit gerundet werden. Es verwandelt den Rundungsfehler, der der Musik folgen und bei leisen Ausblendungen wie ein kratziges Brummen klingen kann, in ein gleichmäßiges Rauschen weit unter der Musik.

| Wahl | Was sie tut |
|---|---|
| `Aus` | Die Samples werden nur gerundet. Wähle das, wenn die Datei in ein anderes Programm geht, das mit höherer Bittiefe arbeitet |
| `TPDF` | Dreieckförmiges Rauschen von ±1 Schritt des letzten Bits, das Standard-Dither. Das Rauschen ist über das ganze Spektrum flach |
| `TPDF + Noise-Shaping` | Dasselbe Rauschen, wobei der Rundungsfehler zu den höchsten Frequenzen verschoben wird, wo das Ohr am wenigsten empfindlich ist. Das ist der Standard |

Dither gilt nur für 16- und 24-Bit-WAV, -FLAC und -AIFF. 32-Bit-Float-Dateien behalten jeden Wert exakt, und die Encoder von MP3, OGG und M4A runden selbst. Das Dither-Rauschen beginnt immer gleich, daher sind zwei Exporte desselben Songs identisch.

## Resampling-Qualität

Ein Sample, das auf einer anderen Tonhöhe oder mit einer anderen Samplerate als seiner eigenen gespielt wird, muss zwischen seinen gespeicherten Werten gelesen werden. `Einstellungen › Audio › Resampling-Qualität` legt fest, wie, so wie die Einstellung von FL Studio: `2-Punkt linear` und `6-Punkt Hermite` sind am günstigsten, die `sinc`-Optionen sind sauberer, und je mehr Punkte, desto weniger Aliasing bei hohen Tonhöhen, aber desto mehr CPU. Der Standard, 24-Punkt-Sinc, ist der von FL Studio. Ab 64 Punkten wachsen die CPU-Kosten beim Abspielen stark.

Die Einstellung gilt für die Wiedergabe. Mit eingeschaltetem `HQ für alle Plugins` nutzt ein Export 32-Punkt-Sinc, wie der Render von FL Studio. Ist es aus, nutzt der Export die Einstellung.

## Stems und Spuren

![Das Export-Fenster auf FLAC, mit einer Datei pro Mixer-Insert, insgesamt neun Dateien](/assets/img/wiki/export-flac-stems.webp)

`Dateien` hat drei Stem-Modi:

- `Je Mixer-Insert (Stems)`: eine Datei für jedes Insert, das Ton bekommt.
- `Eine pro Kanal (Stems)`: eine Datei für jeden Kanal, der spielt.
- `Eine pro Kanal, nur Instrumente (ohne Sends oder Busse)`.

Hake `Auch den Gesamtmix` an, um den Mix neben den Stems zu bekommen. Die Zeile unten zeigt, wie viele Dateien geschrieben werden.

Wenn der Song Abschnitte in der Abschnittsspur hat, schneidet `Eine Datei pro Abschnitt` ihn an den Abschnitten und benennt jede Datei nach ihrem Abschnitt. Bei Stems bekommt jeder Abschnitt einen eigenen Satz. Die Taste daneben (anfangs `Alle`) öffnet die Liste der Abschnitte: Entferne das Häkchen bei denen, die du nicht als Datei willst. Die Häkchen werden mit dem Projekt gespeichert. Willst du die Namen selbst bestimmen, setze `$section` in den Dateinamen: `$section` allein ergibt `Rain.wav` und `Door.wav`, und ein zweiter Abschnitt namens Rain wird zu `Rain 2.wav`. Ist `Video (MP4)` angekreuzt, bekommt jeder Abschnitt auch sein eigenes Video. Ein Abschnitt ohne Video-Clip bekommt keins, und die Meldung am Ende nennt ihn. Steht `Ausklang` auf `Rest ausklingen lassen`, klingt der Ton eines Abschnitts über sein Ende hinaus aus, und sein Video läuft genauso lange weiter, bis ins Bild des nächsten Abschnitts. Wähle `Rest abschneiden` für ein Video, das genau mit seinem Abschnitt endet.

`Datei › Exportieren › Alle Playlist-Spuren` und `Alle Playlist-Spurgruppen` schreiben eine Datei pro Playlist-Spur oder pro Gruppe. Im Menü des Mixers öffnet `Aufnahme auf Festplatte › Aufnahmebereite Inserts in WAV-Datei(en) rendern...` (`Alt+R`) das Export-Fenster nur für die scharfgeschalteten Inserts.

## Viele Dateien auf einmal umwandeln

`Tools › Audiodateien umwandeln...` macht aus Audiodateien oder ganzen Ordnern WAV, AIFF, FLAC, MP3, OGG oder M4A, ohne Projekt. M4A gibt es nur unter Windows und macOS.

1. Zieh Dateien oder Ordner auf das Fenster, oder nimm `Dateien hinzufügen...`.
2. Wähle das Format unter `Umwandeln in` und ob die neuen Dateien `Neben jede Quelldatei` oder `In einen Ordner` kommen.
3. Klicke auf `Umwandeln`.

Die Quelldateien werden nie verändert, und keine vorhandene Datei wird ersetzt: Unter `Falls vorhanden` wählst du zwischen `Nummer anhängen` und `Datei überspringen`. `Tags, Marker und Loops behalten` nimmt sie mit, wenn das neue Format sie aufnehmen kann. `Pegel`, `Stille an den Enden` und `Ein- und ausblenden` ändern nichts, bis du sie einstellst.

Bei einer Datei, die sich nicht umwandeln lässt, steht der Grund in der Liste. Im Browser klickst du mit rechts auf eine Datei oder einen Ordner und wählst `Umwandeln...`.

## Weitere Einträge des Menüs Exportieren

| Befehl | Taste | Was er tut |
|---|---|---|
| `MIDI-Datei...` | `Ctrl+Shift+M` | Schreibt die Noten als Standard-MIDI-Datei (`.mid`) |
| `Mastern...` | `Ctrl+Alt+M` | Rendert das Projekt und mastert es auf einen Lautheitswert in LUFS, auf deinem Computer |
| `Gezipptes Loop-Paket...` | keine | Das Projekt und jedes Sample, das es nutzt, in einer `.zip`, als gezipptes Loop-Paket von FL Studio |
| `Projektdatendateien...` | keine | Kopiert jede vom Projekt genutzte Datei in einen Ordner deiner Wahl; das Projekt nutzt weiter seine eigenen Dateien |
| `FL Studio-Projekt...` | keine | Eine `.flp` oder ein gezipptes Loop-Paket mit jedem Sample |
| `Ableton-Live-Set (.als)...` | keine | Ein Set für Live 12 oder Live 11 |
| `DAWproject (.dawproject)...` | keine | Ein Projekt für Bitwig Studio, Studio One, Cubase und andere Programme, die DAWproject lesen |
| `Für andere Apps...` | keine | Ein Ordner mit Stems, MIDI-Dateien, einem Live-Set, einem FL-Studio-Projekt, dem Mixdown und einer README, auf Wunsch gezippt |
| `Projektknochen...` | keine | Presets und Bewertungen von Kanälen und Effekten, in einem Ordner |

## Export nach FL Studio, Ableton Live und DAWproject

Die `.flp` ist ein FL-Studio-2026-Projekt. Sampler, Audioclips, die eigenen Generatoren und Effekte von FL Studio, Plugins von Drittanbietern, Patterns, die Playlist, der Mixer und die Automation gehen mit ihren Einstellungen hinüber. Für Dinge, die FL Studio nicht hat, wählst du zwischen `Zu Audio rendern (klingt gleich)` und `Das nächstliegende FL-Plugin verwenden (bleibt bearbeitbar, kann anders klingen)`. Bei der zweiten Wahl werden Instrumente nur für LYNX weggelassen. Modulatoren, die der Songposition folgen, werden zu Automationsclips: Ein synchronisierter LFO wird zum Clip-LFO von FL Studio, und Steps, Zufallsquellen und Makros werden zu Punkten. Follower, Hüllkurven, Keytrack und Velocity werden weggelassen. Ein Bericht listet, was gerendert, ersetzt oder weggelassen wurde. Details stehen unter [Umstieg von FL Studio](/wiki/coming-from-fl-studio/).

Die `.als` enthält pro Kanal eine MIDI-Spur, Audiospuren, Gruppen, Returns, Sends, Racks und Drum Racks, VST2- und VST3-Plugins mit ihrem Zustand, Marker sowie Automation von Lautstärke, Pan und Tempo. Die eigenen Instrumente und Effekte von LYNX SHARE werden nicht umgewandelt, ihre Spuren und Noten bleiben aber erhalten. Helix ist die Ausnahme: Es wird zu Wavetable von Live. Automation von Effektparametern und Routen von Insert zu Insert entfallen. Details stehen unter [Umstieg von Ableton Live](/wiki/coming-from-ableton/).

Die `.dawproject` enthält Spuren, Ordner, Clips, Noten, Audio mit seinen Warp-Markern, Automation, Tempo, Marker, den Mixer mit Sends sowie VST3-, VST2- und CLAP-Plugins mit ihrem Zustand. Die eigenen Instrumente und Effekte von LYNX SHARE werden so geschrieben, dass LYNX SHARE sie wieder öffnen kann. Das Clip-Raster, andere Arrangements und einige Details pro Note entfallen, und ein Bericht listet sie auf.

`Datei › Kopie als FL-Studio-Mobile-Projekt (.flm) speichern...` schreibt eine `.flm` für FL Studio Mobile und kopiert die Samples in einen Ordner `<name> Samples` daneben. Vor dem Speichern listet ein Fenster auf, was die Kopie verliert, wie bei `Datei › Eine Kopie für ein älteres LYNX speichern...`. Die `.flm` behält die Noten und Patterns (FL Studio Mobile hat ein Pattern pro Spur), Tempo, Schläge pro Takt, Tonart und Akkordset, Pegel, Panning, Stumm und Solo des Mixers und die Sends auf Busse, die eigenen Instrumente von FL Studio Mobile (MiniSynth, SuperSaw, GMSynth und Transistor Bass sowie den MiniSynth und Transistor Bass von FL Studio), Drum-Sampler als Drum-Kit, Layer als Rack mit mehreren Instrumenten, jeden Pocket-Effekt (FLM) mit seinem Mix sowie Audioclips mit Pegel, Panning, Tonhöhe und Umkehrung. Sie schreibt außerdem den DW Sampler (mit seinen Zonen) und 3x Osc sowie Automationsclips für Mixer-Pegel und Panning, für die Pocket-Effekte (FLM) und für die eigenen Werte von DW Sampler und GMSynth. Andere Instrumente (vorerst auch der Slicer und der SoundFont Player von FL Studio Mobile) behalten ihre Noten auf dem MiniSynth von FL Studio Mobile, und Effekte ohne FLM-Modul sowie die Automation anderer Ziele, etwa der eigenen Regler der Synths und von Plugins von Drittanbietern, fallen weg; alles steht in der Liste.

## Gut zu wissen

- `Dither` ist bei MP3, OGG, M4A und 32-Bit-WAV ausgegraut, und die Tempo- und Marker-Optionen sind bei jedem Format außer WAV ausgegraut.
- Bei `Playlist-Auswahl` ohne Auswahl in der Playlist wird der ganze Song gerendert. Das Fenster warnt dich.
- Ist das Master-Insert stummgeschaltet, warnt das Fenster, dass die Datei stumm sein wird.
- `Video (MP4)` unter `Auch speichern` erscheint nur, wenn das Projekt ein Video auf einer eingeschalteten Spur hat, und braucht FFmpeg. Es schreibt deine Videospuren so, wie das Videofenster sie zeigt, mit dem Mix als Ton: die obere Spur zuerst, schwarz, wo kein Clip liegt. Der Ton der Videodateien selbst bleibt weg, wie beim Abspielen in LYNX SHARE. Willst du ihn verwenden, klicke mit rechts auf den Clip und wähle `Ton in einen Audioclip extrahieren`. Mit `Song (Playlist)` läuft das Video bis zum Ende seines letzten Clips weiter, nach dem Ende der Musik in Stille. Bei einem einzelnen Pattern, Stems oder einem Export in Echtzeit wird es nicht geschrieben; das Fenster sagt das neben dem Häkchen.
- `In Echtzeit über die Hardware rendern` erscheint nur, wenn das Projekt ein aktives Hardware-Insert hat. Dieser Export dauert so lang wie der Song.
- Übersteuerungen: 16-Bit- und 24-Bit-Dateien sowie MP3, OGG und M4A schneiden jedes Sample über Vollaussteuerung (0 dBFS) auf Vollaussteuerung ab, was hart klingen kann. Ein 32-Bit-Float-WAV behält die Übersteuerungen, sodass es später ohne Schaden leiser gemacht werden kann. Siehe [Headroom und Übersteuerungen](/wiki/mixer/#headroom-and-overs).
- Nulltests: Zwei Exporte desselben Projekts sind Sample für Sample identisch. Fruity Reeverb 2 addiert in seinem Tank eine Konstante von 10⁻²⁰ (etwa −400 dB), damit sein Ausklang die CPU nicht bremst (denormale Zahlen); in einem stillen Teil kann ein Nulltest gegen einen anderen Render daher einen so kleinen Rest zeigen. Er liegt weit unter allem, was eine Datei speichern kann.
- Beim Rendern in Audio, wenn ein Insert in einen Audioclip gebounct wird, spielt dieser in dieser Version etwa 5 dB lauter als das Insert, das er ersetzt.
- Um ein Projekt auf einen anderen Computer zu bringen, kopiert `Datei › Alles sammeln und speichern` die Samples und Aufnahmen von außerhalb des Projektordners hinein (`Datei › Immer sammeln und speichern` macht das bei jedem Speichern), und `Datei › Exportieren › Gezipptes Loop-Paket...` packt das Projekt und jede Datei, die es benutzt, in eine einzige `.zip`.

## Siehe auch

- [Dateiformate](/wiki/file-formats/)
- [Kommandozeile](/wiki/command-line/)
- [Umstieg von FL Studio](/wiki/coming-from-fl-studio/)
- [Umstieg von Ableton Live](/wiki/coming-from-ableton/)
- [Mixer](/wiki/mixer/)
