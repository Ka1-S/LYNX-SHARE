---
source: d9c02627e2
review: machine-translated parts (.agr and .scr rows, round 190zx), native review due in 0.1.36; export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE slaat projecten op als `.lynx`-bestanden. Het opent ook projecten van andere programma's, laadt de gangbare audiobestanden en exporteert audio, MIDI en projecten voor andere programma's. De tabel toont elk formaat van 0.1.33 alpha.

Een project dat uit het formaat van een ander programma is geopend, is een import. `Bestand › Opslaan` vraagt dan waar een `.lynx`-bestand moet komen, en het originele bestand wordt nooit gewijzigd.

## Een project van een ander programma openen

1. Kies `Bestand › Openen...` (`Ctrl+O`).
2. Kies een `.flp`-, `.als`-, `.flm`-, `.dawproject`-, `.band`-, `.blx`-, `.mmp`-, `.mmpz`-, `.mid`- of `.zip`-bestand of een trackermodule (`.mod`, `.xm`, `.s3m`, `.it`).
3. Kies `Help › Laatste projectimportrapport` om te lezen wat benaderd of weggelaten is.
4. Kies `Bestand › Opslaan` en kies waar het `.lynx`-bestand moet komen.

## Formaten

| Formaat | Openen | Opslaan / Exporteren | Opmerkingen |
|---|---|---|---|
| `.lynx` | `Bestand › Openen...` | `Bestand › Opslaan`, met automatisch opslaan | Het eigen projectformaat van LYNX SHARE (JSON). `Bestand › Een kopie opslaan voor een oudere LYNX...` schrijft een kopie die 0.1.27, 0.1.28, 0.1.29, 0.1.30, 0.1.31 of 0.1.32 opent, en somt op wat die versie niet kan bewaren |
| `.zip` | `Bestand › Openen...` pakt het uit naar een map en opent het project erin | `Bestand › Exporteren › Gezipt looppakket...` | Opent ook het gezipte looppakket van FL Studio |
| `.lynxpack` | Opent na een samenvatting. Een deel wordt samengevoegd met het project van de host | `Bestand › Online sessie › Project versturen...` | Een project of een deel dat in een [online sessie](/wiki/online-sessions/) is verstuurd. Delen met plugins van derden reizen mee als audiorenders plus de plugininstellingen |
| `.flp` | `Bestand › Openen...` | `Bestand › Exporteren › FL Studio-project...`, een FL Studio 2026-project of een gezipt looppakket | Native plugins spelen op nagebouwde engines van wisselende exactheid. FLEX-packs worden nooit geopend. Bij export worden instrumenten en effecten die alleen in LYNX bestaan naar audio gerenderd of vervangen door de dichtstbijzijnde FL-plugin, en modulators worden weggelaten. Zie [Overstappen van FL Studio](/wiki/coming-from-fl-studio/) |
| `.flm` | `Bestand › Openen...` | `Bestand › Een kopie opslaan als FL Studio Mobile-project (.flm)...` | FL Studio Mobile-project. Gedeeltelijk: andere instrumenten dan MiniSynth, Transistor Bass, 3x Osc, GMSynth, SuperSaw, DW Sampler, de Slicer en DirectWave spelen de ingebouwde synth. De export is een kopie: ze bewaart de noten, het tempo, de mixer, de eigen instrumenten van FL Studio Mobile, de DW Sampler, 3x Osc, drumkits, effecten en de automatisering van mixerniveau, panning, effecten, DW Sampler en GMSynth, met de samples ernaast. In de kopie houden andere instrumenten hun noten op de MiniSynth, en effecten zonder FLM-module en automatisering van andere doelen (de eigen knoppen van de synths, plugins van derden) vallen weg; een venster somt alles op voor het opslaan. |
| `.als` | `Bestand › Openen...`, sets van Live 11 en 12 | `Bestand › Exporteren › Ableton Live-set (.als)...`, voor Live 12 of Live 11 | Bij import worden devices van Live zonder equivalent in LYNX SHARE weggelaten. Bij export worden de eigen instrumenten en effecten van LYNX SHARE niet omgezet (Helix wordt Wavetable), en vervallen automatisering van effectparameters en routes van insert naar insert. Zie [Overstappen van Ableton Live](/wiki/coming-from-ableton/) |
| `.dawproject` | `Bestand › Openen...` | `Bestand › Exporteren › DAWproject (.dawproject)...` | Het open uitwisselingsformaat van Bitwig, Studio One, Cubase en andere apps: tracks, mappen, clips, noten, audio met zijn warpmarkers, automatisering, tempo, markers, de mixer met sends, en VST3-, VST2- en CLAP-plugins met hun status. Noteneffecten en MIDI-expressies worden bij import weggelaten; het clipraster, andere arrangementen en enkele details per noot bij export. Beide richtingen vermelden wat is weggelaten |
| `.band` | `Bestand › Openen...` (het pakket, zijn `projectData`-bestand of een zip ervan) | Nee | GarageBand 10- of GarageBand voor iOS-project, als tracks van de Eenvoudige lay-out. Gedeeltelijk: instrumenttracks spelen de ingebouwde synth en drums, behalve Sampler-instrumenten die in GarageBand voor iOS zijn gemaakt. Projecten van GarageBand 11 en ouder zijn niet leesbaar |
| `.blx` | `Bestand › Openen...`, of zijn map met de import `Map...` van de Eenvoudige lay-out | Nee | BandLab-project dat door Cakewalk of Sonar is gedownload, als tracks van de Eenvoudige lay-out met regio's, tempo, toonsoort, de mix, volume- en panautomatisering en de gebruikelijke effecten. Gedeeltelijk: de instrumentgeluiden en andere pedalen van BandLab staan in het importrapport |
| `.mmp`, `.mmpz` | `Bestand › Openen...`, een drop op het venster of een dubbelklik in de Browser | Nee | LMMS 1.2- en 1.3-project: Song Editor-tracks met hun patterns, de Beat/Bassline-(Pattern-)editor als patterns, sampletracks, automatisering van volume, pan, pitch, mixerniveaus en tempo, en de FX-mixer met zijn sends. TripleOscillator speelt op 3x Osc, AudioFileProcessor op de Sampler, Kicker op LYNX Kick en Sf2 Player op LYNX Soundfont. Gedeeltelijk: andere instrumenten worden lege Sampler-kanalen, en LADSPA-effecten, de meeste LMMS-effecten, DrumSynth-samples en controllers staan in het importrapport |
| `.mid`, `.midi` | `Bestand › Openen...` maakt een nieuw project. `Bestand › Importeren › MIDI-bestand...` en de Piano Roll importeren in het huidige | `Bestand › Exporteren › MIDI-bestand...` (`Ctrl+Shift+M`) | |
| `.mod`, `.xm`, `.s3m`, `.it` | `Bestand › Openen...` | Nee | Trackermodules (ProTracker, FastTracker 2, Scream Tracker 3, Impulse Tracker). De instrumenten worden Sampler-kanalen met hun samples, het nummer wordt patternclips met zijn tempowisselingen, en `Beeld › Tracker` bewerkt de noten. Gedeeltelijk: effecten zoals slides, vibrato en arpeggio's, envelopes en volumewijzigingen op een klinkende noot staan in het importrapport |
| `.wav` | Als sample of audioclip. De cuepunten en regio's verschijnen als vlaggetjes op de clip, en `Markers van het bestand naar de Playlist kopiëren` in het clipmenu maakt er songmarkeringen van | `Bestand › Exporteren › Wave-bestand...`, 16-bit, 24-bit of 32-bit float | Optioneel dither, tempo-informatie, loopmarkeringen en Playlistmarkeringen |
| `.mp3` | Als sample of audioclip | `Bestand › Exporteren › MP3-bestand...` | Constante bitrate, of variabele (VBR, kwaliteit 0 tot 9) |
| `.ogg` | Als sample of audioclip | `Bestand › Exporteren › OGG-bestand...` | |
| `.flac` | Als sample of audioclip | `Bestand › Exporteren › FLAC-bestand...`, compressie 0 tot 8 | Verliesvrij op elk niveau |
| `.aif`, `.aiff` | Als sample of audioclip | `Bestand › Exporteren › AIFF-bestand...`, 16-bit of 24-bit | |
| `.m4a`, `.aac` | Als sample of audioclip | `Bestand › Exporteren › M4A-bestand...` (`.m4a`) | AAC (en Apple Lossless in `.m4a`). Geopend met de decoder van het systeem op Windows en macOS; op Linux met ffmpeg, als het geïnstalleerd is (anders legt LYNX SHARE uit hoe je het installeert). In de Browser weergegeven zoals de andere samples. Export: AAC met de encoder van het systeem op Windows en macOS; niet beschikbaar op Linux |
| `.wv` | Als sample | Nee | WavPack-samples, zoals meegeleverd in de packs van FL Studio |
| `.opus`, `.webm`, `.weba`, `.mka` | Als sample of audioclip | Nee | Opus (Ogg Opus, ook in `.ogg`) en WebM- / Matroska-audio met Opus of Vorbis, door LYNX SHARE zelf gelezen op elk systeem (geen ffmpeg). Een `.webm` of `.mkv` met een videotrack opent in plaats daarvan als video |
| `.sf2`, `.sf3` | Gespeeld door LYNX Soundfont. Een preset opent ook als DirectWave-programma: `Openen in DirectWave` of `Naar de geselecteerde DirectWave sturen` in de Browser, of `Programma / bank openen...` van DirectWave | Nee | SoundFonts. Als DirectWave-programma komen de zones, loops, stemming, de volume-envelope, het filter, de modulatie-envelope en het vibrato op de regelaars van DirectWave |
| `.sfz` | Dubbelklik in de Browser, een drop op het Channel Rack, of `Programma / bank openen...` van DirectWave | Nee | SFZ-instrumenten met de samples die het bestand noemt (gespeeld door LYNX Soundfont) |
| `.dwp`, `.dwb` | Dubbelklik in de Browser, een drop op het Channel Rack, of `Programma / bank openen...` van DirectWave | Opslaan van programma's en banken van DirectWave | Programma's en banken van DirectWave. De samples worden gezocht waar DirectWave ze zoekt |
| `.gig` | Als DirectWave-kanaal | Nee | GigaStudio-instrumenten: velocitylagen, round robin, release-trigger-samples, keyswitches, loops, stemming, de amp-envelope en gecomprimeerde samples. Filters, LFO's en crossfades staan in het importrapport |
| `.nki` | Als DirectWave-kanaal, of `Programma / bank openen...` van DirectWave | Nee | Onbeschermde Kontakt-instrumenten (Kontakt 1 tot en met 8): zones, loops, stemming, round robin, release-trigger- en keyswitch-groepen. Een instrument met scripts brengt zijn samples en mapping mee. Beschermde libraries worden geweigerd en nooit ontsleuteld: laad daarvoor Kontakt als plugin |
| `.exs` | Dubbelklik in de Browser, een drop op het Channel Rack, of `Programma / bank openen...` van DirectWave | Nee | EXS24- / Sampler-instrumenten van Logic |
| `.dspreset` | Dubbelklik in de Browser, een drop op het Channel Rack, of `Programma / bank openen...` van DirectWave | Nee | Decent Sampler-presets |
| `.ncw` | Als sample of audioclip | Nee | De gecomprimeerde samples van Kontakt |
| `.fst` | Vanuit de Browser | Nee | Preset van een native plugin van FL Studio. Alleen voor de plugins waarvoor LYNX SHARE een engine heeft |
| `.fsc` | Piano Roll en Event-editor | Piano Roll en Event-editor | Score- en automatiseringsbestand van FL Studio |
| `.agr` | `Een groovebestand importeren...` van de Groove Pool | Nee | Groovebestand van Ableton Live: de timing en accenten van de noten van de sjabloon, Base, Quantize, Timing, Random en Velocity. De eigen Groove Pool van een Live-set komt mee met de `.als` |
| `.scr` | Onder `Indeling` in het menu van het typtoetsenbord, uit de map `Typing to piano` van FL Studio en die van LYNX SHARE zelf | Nee | Indeling van het typtoetsenbord van FL Studio. Gedeeltelijk: de noten van de toetsen en vergrendelde toetsen worden gelezen |
| `.lynxpreset`, `.fxp`, `.fxb`, `.vstpreset` | `Presetbestand laden...` in het presetmenu van een gehoste plugin | `Preset opslaan...` en `Presetbestand exporteren...` | Presets van plugins van derden. `.fxp` en `.fxb` zijn voor VST2-plugins en `.vstpreset` voor VST3-plugins, en alleen zolang de plugin binnen LYNX SHARE draait |
| Videobestand | `Bestand › Importeren › Videobestand...` zet een video op de Playlist | `Video (MP4)` onder `Ook opslaan` in het exportvenster | Import gebruikt op Windows en macOS de decoders van het systeem en heeft op Linux FFmpeg nodig. Export heeft FFmpeg nodig |

## Andere exports

| Opdracht | Wat het doet |
|---|---|
| Optie `Bestanden` van het exportvenster | Stems: één bestand per mixer-insert, per kanaal, of per kanaal met alleen instrumenten |
| `Hardware-uitgangen, elk één kanaal (LYNX)` in het vak `Kanalen` van het exportvenster | Eén bestand met een kanaal per uitgang van het audioapparaat, zoals de uitgangsvakken van de Mixer de inserts daarheen sturen (5.1- of 7.1-beds, stems voor een liveset). WAV of AIFF; FLAC tot 8 kanalen |
| `Bestand › Exporteren › Alle Playlist-tracks` | Eén bestand per Playlist-track |
| `Bestand › Exporteren › Alle Playlist-trackgroepen` | Eén bestand per trackgroep |
| `Bestand › Exporteren › Masteren...` | Rendert het project en masterd het op een loudnessdoel, op je eigen computer |
| `Bestand › Exporteren › Voor andere apps...` | Eén map met stems, MIDI-bestanden, een Ableton Live-set, een FL Studio-project, de mixdown en een README, gezipt als je wilt |
| `Bestand › Exporteren › Projectbotten...` | Schrijft kanaal- en effectpresets en scores naar een map |

Het exportvenster rendert het nummer, het huidige pattern of de selectie in de Playlist.

## Vanaf de opdrachtregel

Op Windows heet het programma `LYNX.exe`. Op macOS en Linux heet het `LYNX`.

```
LYNX.exe project.lynx                       open a project (any file File › Open takes)
LYNX.exe --export project.flp out.flac      render the song (wav, flac, ogg, mp3, aif; m4a on Windows and macOS)
LYNX.exe --stems project.flp base.wav       one WAV per mixer insert that has sound
LYNX.exe --export-flp project.lynx out.flp  write an FL Studio project
```

`--export`, `--stems` en `--export-flp` accepteren ook een `.als` als invoer.

## Goed om te weten

- Audiobestanden langer dan 30 seconden worden vanuit een schijfcache gestreamd.
- Een `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx` of `.mmp` / `.mmpz` wordt bij opslaan nooit geschreven. De exportopdrachten schrijven nieuwe bestanden.
- `.wv`-, `.opus`-, `.webm`-, `.weba`- en `.mka`-bestanden worden alleen gelezen.
- Een `.zip` wordt eerst naar een map uitgepakt, daarna wordt het project erin geopend.
- De eigen `.bwproject`-bestanden van Bitwig Studio openen niet. Exporteer in Bitwig een DAWproject en open dat, en ga terug met `Bestand › Exporteren › DAWproject (.dawproject)...`.

## Gerelateerd

- [Projecten importeren](/wiki/importing-projects/)
- [Exporteren](/wiki/exporting/)
- [Opdrachtregel](/wiki/command-line/)
- [Overstappen van FL Studio](/wiki/coming-from-fl-studio/)
- [Overstappen van Ableton Live](/wiki/coming-from-ableton/)
