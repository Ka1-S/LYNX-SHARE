---
source: d9c02627e2
review: machine-translated parts (.agr and .scr rows, round 190zx), native review due in 0.1.36; export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE speichert Projekte als `.lynx`-Dateien. Es öffnet auch Projekte anderer Programme, lädt die gängigen Audiodateien und exportiert Audio, MIDI und Projekte für andere Programme. Die Tabelle listet jedes Format von 0.1.33 alpha.

Ein Projekt, das aus dem Format eines anderen Programms geöffnet wurde, ist ein Import. `Datei › Speichern` fragt dann, wohin die `.lynx`-Datei geschrieben werden soll, und die Originaldatei wird nie verändert.

## Ein Projekt aus einem anderen Programm öffnen

1. Wähle `Datei › Öffnen...` (`Ctrl+O`).
2. Such eine `.flp`-, `.als`-, `.flm`-, `.dawproject`-, `.band`-, `.blx`-, `.mmp`-, `.mmpz`-, `.mid`- oder `.zip`-Datei oder ein Tracker-Modul (`.mod`, `.xm`, `.s3m`, `.it`) aus.
3. Wähle `Hilfe › Letzter Projekt-Importbericht`, um zu lesen, was angenähert oder weggelassen wurde.
4. Wähle `Datei › Speichern` und such aus, wohin die `.lynx`-Datei geschrieben wird.

## Formate

| Format | Öffnen | Speichern / Exportieren | Hinweise |
|---|---|---|---|
| `.lynx` | `Datei › Öffnen...` | `Datei › Speichern`, mit Autosave | Das eigene Projektformat von LYNX SHARE (JSON). `Datei › Eine Kopie für ein älteres LYNX speichern...` schreibt eine Kopie, die 0.1.27, 0.1.28, 0.1.29, 0.1.30, 0.1.31 oder 0.1.32 öffnet, und listet auf, was diese Version nicht behalten kann |
| `.zip` | `Datei › Öffnen...` entpackt es in einen Ordner und öffnet das Projekt darin | `Datei › Exportieren › Gezipptes Loop-Paket...` | Öffnet auch das gezippte Loop-Paket von FL Studio |
| `.lynxpack` | Öffnet sich nach einer Zusammenfassung. Ein Part wird in das Projekt des Hosts eingefügt | `Datei › Online-Session › Projekt senden...` | Ein Projekt oder ein Part, der in einer [Online-Session](/wiki/online-sessions/) gesendet wurde. Parts mit Plugins von Drittanbietern reisen als Audio-Renders plus Plugin-Einstellungen |
| `.flp` | `Datei › Öffnen...` | `Datei › Exportieren › FL Studio-Projekt...`, ein FL-Studio-2026-Projekt oder ein gezipptes Loop-Paket | Native Plugins laufen auf nachgebauten Engines unterschiedlicher Genauigkeit. FLEX-Packs werden nie geöffnet. Beim Export werden Instrumente und Effekte nur für LYNX in Audio gerendert oder durch das nächstliegende FL-Plugin ersetzt, und Modulatoren werden weggelassen. Siehe [Umstieg von FL Studio](/wiki/coming-from-fl-studio/) |
| `.flm` | `Datei › Öffnen...` | `Datei › Kopie als FL-Studio-Mobile-Projekt (.flm) speichern...` | FL-Studio-Mobile-Projekt. Unvollständig: Andere Instrumente als MiniSynth, Transistor Bass, 3x Osc, GMSynth, SuperSaw, DW Sampler, der Slicer und DirectWave spielen den eingebauten Synth. Der Export ist eine Kopie: Sie behält die Noten, das Tempo, den Mixer, die eigenen Instrumente von FL Studio Mobile, den DW Sampler, 3x Osc, Drum-Kits, Effekte und die Automation von Mixer-Pegel, Panning, Effekten sowie DW Sampler und GMSynth, mit den Samples daneben. In der Kopie behalten andere Instrumente ihre Noten auf dem MiniSynth, und Effekte ohne FLM-Modul sowie die Automation anderer Ziele (die eigenen Regler der Synths, Plugins von Drittanbietern) fallen weg; ein Fenster listet alles vor dem Speichern auf. |
| `.als` | `Datei › Öffnen...`, Sets von Live 11 und 12 | `Datei › Exportieren › Ableton-Live-Set (.als)...`, für Live 12 oder Live 11 | Beim Import entfallen Devices von Live ohne Entsprechung in LYNX SHARE. Beim Export werden die eigenen Instrumente und Effekte von LYNX SHARE nicht umgewandelt (Helix wird zu Wavetable), und Automation von Effektparametern sowie Routen von Insert zu Insert entfallen. Siehe [Umstieg von Ableton Live](/wiki/coming-from-ableton/) |
| `.dawproject` | `Datei › Öffnen...` | `Datei › Exportieren › DAWproject (.dawproject)...` | Das offene Austauschformat von Bitwig, Studio One, Cubase und anderen Programmen: Spuren, Ordner, Clips, Noten, Audio mit seinen Warp-Markern, Automation, Tempo, Marker, der Mixer mit Sends und VST3-, VST2- und CLAP-Plugins mit ihrem Zustand. Notenmodulationen und MIDI-Expressions entfallen beim Import; das Clip-Raster, andere Arrangements und einige Details pro Note beim Export. In beiden Richtungen wird aufgelistet, was entfallen ist |
| `.band` | `Datei › Öffnen...` (das Paket, seine `projectData`-Datei oder ein Zip davon) | Nein | GarageBand-10- oder GarageBand-für-iOS-Projekt, als Spuren im Einfachen Arbeitsablauf. Unvollständig: Instrumentenspuren spielen den eingebauten Synth und die Drums, außer Sampler-Instrumenten, die in GarageBand für iOS gemacht wurden. Projekte aus GarageBand 11 und älter sind nicht lesbar |
| `.blx` | `Datei › Öffnen...`, oder sein Ordner mit dem Import `Ordner...` des Einfachen Arbeitsablaufs | Nein | BandLab-Projekt, das von Cakewalk oder Sonar heruntergeladen wurde, als Spuren im Einfachen Arbeitsablauf mit Regionen, Tempo, Tonart, dem Mix, Lautstärke- und Pan-Automation und den gängigen Effekten. Unvollständig: Die Instrumentenklänge und andere Pedale von BandLab stehen im Importbericht |
| `.mmp`, `.mmpz` | `Datei › Öffnen...`, ein Ablegen auf das Fenster oder ein Doppelklick im Browser | Nein | LMMS-1.2- und -1.3-Projekt: Song-Editor-Spuren mit ihren Patterns, der Beat/Bassline-(Pattern-)Editor als Patterns, Sample-Spuren, Automation von Lautstärke, Pan, Tonhöhe, Mixer-Pegeln und Tempo sowie der FX-Mixer mit seinen Sends. TripleOscillator spielt auf 3x Osc, AudioFileProcessor auf dem Sampler, Kicker auf LYNX Kick und Sf2 Player auf LYNX Soundfont. Unvollständig: Andere Instrumente werden zu leeren Sampler-Kanälen, und LADSPA-Effekte, die meisten LMMS-Effekte, DrumSynth-Samples und Controller stehen im Importbericht |
| `.mid`, `.midi` | `Datei › Öffnen...` erzeugt ein neues Projekt. `Datei › Importieren › MIDI-Datei...` und das Piano Roll importieren ins aktuelle | `Datei › Exportieren › MIDI-Datei...` (`Ctrl+Shift+M`) | |
| `.mod`, `.xm`, `.s3m`, `.it` | `Datei › Öffnen...` | Nein | Tracker-Module (ProTracker, FastTracker 2, Scream Tracker 3, Impulse Tracker). Die Instrumente werden zu Sampler-Kanälen mit ihren Samples, der Song wird zu Pattern-Clips mit seinen Tempowechseln, und `Ansicht › Tracker` bearbeitet die Noten. Teilweise: Effekte wie Slides, Vibrato und Arpeggios, Hüllkurven und Lautstärkeänderungen auf einer klingenden Note stehen im Importbericht |
| `.wav` | Als Sample oder Audioclip. Seine Cue-Punkte und Regionen erscheinen als Fähnchen auf dem Clip, und `Marker der Datei in die Playlist kopieren` im Clip-Menü macht daraus Song-Marker | `Datei › Exportieren › Wave-Datei...`, 16-Bit, 24-Bit oder 32-Bit Float | Optional Dither, Tempoinformation, Loop-Marker und Playlist-Marker |
| `.mp3` | Als Sample oder Audioclip | `Datei › Exportieren › MP3-Datei...` | Konstante Bitrate oder variable Bitrate (VBR-Qualität 0 bis 9) |
| `.ogg` | Als Sample oder Audioclip | `Datei › Exportieren › OGG-Datei...` | |
| `.flac` | Als Sample oder Audioclip | `Datei › Exportieren › FLAC-Datei...`, Kompression 0 bis 8 | Auf jeder Stufe verlustfrei |
| `.aif`, `.aiff` | Als Sample oder Audioclip | `Datei › Exportieren › AIFF-Datei...`, 16-Bit oder 24-Bit | |
| `.m4a`, `.aac` | Als Sample oder Audioclip | `Datei › Exportieren › M4A-Datei...` (`.m4a`) | AAC (und Apple Lossless in `.m4a`). Geöffnet mit dem Decoder des Systems unter Windows und macOS; unter Linux mit ffmpeg, wenn es installiert ist (sonst sagt LYNX SHARE, wie man es installiert). Im Browser wie die anderen Samples aufgelistet. Export: AAC mit dem Encoder des Systems unter Windows und macOS; unter Linux nicht angeboten |
| `.wv` | Als Sample | Nein | WavPack-Samples, wie sie in den Packs von FL Studio mitkommen |
| `.opus`, `.webm`, `.weba`, `.mka` | Als Sample oder Audioclip | Nein | Opus (Ogg Opus, auch in `.ogg`) und WebM- / Matroska-Audio mit Opus oder Vorbis, von LYNX SHARE selbst auf jedem System gelesen (kein ffmpeg). Eine `.webm` oder `.mkv` mit Videospur öffnet sich stattdessen als Video |
| `.sf2`, `.sf3` | Wird von LYNX Soundfont gespielt. Ein Preset öffnet sich auch als DirectWave-Programm: `In DirectWave öffnen` oder `An das ausgewählte DirectWave senden` im Browser oder `Programm / Bank öffnen...` von DirectWave | Nein | SoundFonts. Als DirectWave-Programm werden Zonen, Loops, Stimmung, die Lautstärkehüllkurve, der Filter, die Modulationshüllkurve und das Vibrato auf die Regler von DirectWave übertragen |
| `.sfz` | Doppelklick im Browser, ein Ablegen auf dem Channel Rack oder `Programm / Bank öffnen...` von DirectWave | Nein | SFZ-Instrumente mit den Samples, die die Datei nennt (gespielt von LYNX Soundfont) |
| `.dwp`, `.dwb` | Doppelklick im Browser, ein Ablegen auf dem Channel Rack oder `Programm / Bank öffnen...` von DirectWave | Speichern von Programm und Bank in DirectWave | DirectWave-Programme und -Bänke. Die Samples werden dort gesucht, wo DirectWave sie sucht |
| `.gig` | Als DirectWave-Kanal | Nein | GigaStudio-Instrumente: Velocity-Layer, Round Robin, Release-Trigger-Samples, Keyswitches, Loops, Stimmung, die Amp-Hüllkurve und komprimierte Samples. Filter, LFOs und Crossfades stehen im Importbericht |
| `.nki` | Als DirectWave-Kanal oder über `Programm / Bank öffnen...` von DirectWave | Nein | Ungeschützte Kontakt-Instrumente (Kontakt 1 bis 8): Zonen, Loops, Stimmung, Round Robin, Release-Trigger- und Keyswitch-Gruppen. Ein Instrument mit Skripten bringt seine Samples und sein Mapping mit. Geschützte Bibliotheken werden abgelehnt und nie entschlüsselt: Lade für sie Kontakt als Plugin |
| `.exs` | Doppelklick im Browser, ein Ablegen auf dem Channel Rack oder `Programm / Bank öffnen...` von DirectWave | Nein | EXS24-/Sampler-Instrumente aus Logic |
| `.dspreset` | Doppelklick im Browser, ein Ablegen auf dem Channel Rack oder `Programm / Bank öffnen...` von DirectWave | Nein | Decent-Sampler-Presets |
| `.ncw` | Als Sample oder Audioclip | Nein | Die komprimierten Samples von Kontakt |
| `.fst` | Aus dem Browser | Nein | Preset eines nativen FL-Studio-Plugins. Nur für die Plugins, für die LYNX SHARE eine Engine hat |
| `.fsc` | Piano Roll und Event-Editor | Piano Roll und Event-Editor | Score- und Automationsdatei von FL Studio |
| `.agr` | `Groove-Datei importieren...` im Groove Pool | Nein | Groove-Datei von Ableton Live: Notentimings und Akzente der Vorlage, Base, Quantize, Timing, Random und Velocity. Der eigene Groove Pool eines Live-Sets kommt mit der `.als` |
| `.scr` | Unter `Layout` im Menü der Schreibtastatur, aus dem Ordner `Typing to piano` von FL Studio und dem eigenen von LYNX SHARE | Nein | Layout der Schreibtastatur von FL Studio. Teilweise: Die Noten der Tasten und gesperrte Tasten werden gelesen |
| `.lynxpreset`, `.fxp`, `.fxb`, `.vstpreset` | `Preset-Datei laden...` im Preset-Menü eines gehosteten Plugins | `Preset speichern...` und `Preset-Datei exportieren...` | Presets von Plugins von Drittanbietern. `.fxp` und `.fxb` gelten für VST2-Plugins und `.vstpreset` für VST3-Plugins, und nur solange das Plugin in LYNX SHARE läuft |
| Videodatei | `Datei › Importieren › Videodatei...` legt ein Video in die Playlist | `Video (MP4)` unter `Auch speichern` im Export-Fenster | Der Import nutzt unter Windows und macOS die Decoder des Systems und braucht unter Linux FFmpeg. Der Export braucht FFmpeg |

## Weitere Exporte

| Befehl | Was er tut |
|---|---|
| Option `Dateien` des Export-Fensters | Stems: eine Datei pro Mixer-Insert, pro Kanal oder pro Kanal nur mit Instrumenten |
| `Hardware-Ausgänge, je ein Kanal (LYNX)` im Feld `Kanäle` des Export-Fensters | Eine Datei mit einem Kanal für jeden Ausgang des Audiogeräts, so wie die Ausgangsfelder des Mixers die Inserts dorthin schicken (5.1- oder 7.1-Beds, Stems für ein Live-Setup). WAV oder AIFF; FLAC bis 8 Kanäle |
| `Datei › Exportieren › Alle Playlist-Spuren` | Eine Datei pro Playlist-Spur |
| `Datei › Exportieren › Alle Playlist-Spurgruppen` | Eine Datei pro Spurgruppe |
| `Datei › Exportieren › Mastern...` | Rendert das Projekt und mastert es auf einen Lautheitswert, auf deinem Computer |
| `Datei › Exportieren › Für andere Apps...` | Ein Ordner mit Stems, MIDI-Dateien, einem Ableton-Live-Set, einem FL-Studio-Projekt, dem Mixdown und einer README, auf Wunsch gezippt |
| `Datei › Exportieren › Projektknochen...` | Schreibt Presets und Scores von Kanälen und Effekten in einen Ordner |

Das Export-Fenster rendert den Song, das aktuelle Pattern oder die Auswahl in der Playlist.

## Von der Kommandozeile

Unter Windows heißt das Programm `LYNX.exe`. Unter macOS und Linux heißt es `LYNX`.

```
LYNX.exe project.lynx                       open a project (any file File › Open takes)
LYNX.exe --export project.flp out.flac      render the song (wav, flac, ogg, mp3, aif; m4a on Windows and macOS)
LYNX.exe --stems project.flp base.wav       one WAV per mixer insert that has sound
LYNX.exe --export-flp project.lynx out.flp  write an FL Studio project
```

`--export`, `--stems` und `--export-flp` nehmen als Eingabe auch eine `.als`.

## Gut zu wissen

- Audiodateien über 30 Sekunden werden aus einem Festplatten-Cache gestreamt.
- Eine `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx` oder `.mmp` / `.mmpz` wird beim Speichern nie geschrieben. Die Exportbefehle schreiben neue Dateien.
- `.wv`-, `.opus`-, `.webm`-, `.weba`- und `.mka`-Dateien werden nur gelesen.
- Eine `.zip` wird zuerst in einen Ordner entpackt, dann wird das Projekt darin geöffnet.
- Die eigenen `.bwproject`-Dateien von Bitwig Studio lassen sich nicht öffnen. Exportiere in Bitwig ein DAWproject und öffne dieses, und für den Rückweg nimm `Datei › Exportieren › DAWproject (.dawproject)...`.

## Siehe auch

- [Projekte importieren](/wiki/importing-projects/)
- [Export](/wiki/exporting/)
- [Kommandozeile](/wiki/command-line/)
- [Umstieg von FL Studio](/wiki/coming-from-fl-studio/)
- [Umstieg von Ableton Live](/wiki/coming-from-ableton/)
