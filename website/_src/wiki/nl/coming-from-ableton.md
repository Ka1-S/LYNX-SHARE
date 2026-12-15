---
source: 87922c9b71
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![De Clip-launch-indeling: een clipraster met scenes naast de Playlist](/assets/img/cliplaunch.webp)

LYNX SHARE start in de Pattern-lay-out: een Channel Rack, patterns en een Playlist. De Clipstart-lay-out is optioneel en voegt naast de Playlist een clipraster met scenes toe. LYNX SHARE leest en schrijft `.als`-sets. Het is niet gelieerd aan Ableton.

Deze pagina is ook voor Bitwig Studio-gebruikers: het clipraster werkt op dezelfde manier, en de DAWproject-bestanden (`.dawproject`) van Bitwig openen met `Bestand › Openen...` en worden geschreven door `Bestand › Exporteren › DAWproject (.dawproject)...`.

## Je eerste stappen

1. **Kies de lay-out.** De eerste keer dat LYNX SHARE start, vraagt een welkomstkaart waar je van komt. Klik op `Ableton Live of Bitwig`: de Clipstart-lay-out opent. Later schakel je op elk moment over met `Beeld › Lay-outstijl › Clipstart-lay-out`.
2. **Vul een slot.** Sleep een sample of een pattern uit de Browser naar een slot, of klik met rechts op een leeg slot en kies `Patroon hier plaatsen`.
3. **Start.** Klik op de driehoek links van een clip, of op de driehoek van een scene in de kolom `Scènes` om de hele rij te starten. Of open een van je `.als`-sets (hieronder).

Wat anders is dan in Live:

- De Playlist is het arrangement, en de tracks ervan zijn de kolommen van het raster. Een track die een clip heeft gestart, blijft op het raster totdat je op `Terug naar Playlist` drukt.
- Buiten het raster volgen de toetsen FL Studio. `Ctrl+Z` maakt één stap ongedaan en doet die opnieuw als je nogmaals drukt.
- Alleen een deel van de eigen devices van Live wordt omgezet (zie Goed om te weten). Plugins van derden komen mee met hun staat.
- De Pattern-lay-out, de werkwijze van FL Studio met een Channel Rack en patterns, werkt op hetzelfde project.

## Een Live-set openen

1. Kies `Bestand › Openen...` (`Ctrl+O`) en selecteer het `.als`-bestand. Sets die zijn opgeslagen door Live 11 en Live 12 worden gelezen.
2. Kies `Beeld › Lay-outstijl › Clipstart-lay-out` om met het clipraster te werken, waar de Session-clips en scenes van de set terechtkomen.
3. Gebruik de schakelaar `Grid / Both / Song` in de titelbalk van de Playlist om het raster, de Playlist of beide te tonen.
4. Kies `Bestand › Opslaan`. Het vraagt waar een `.lynx`-bestand moet komen. Het `.als`-bestand blijft ongewijzigd.

`Beeld › Lay-outstijl › Pattern-lay-out (standaard)` gaat terug. Dezelfde keuze staat in `Opties › Algemene instellingen...`. Patterns en het Channel Rack blijven in beide lay-outs beschikbaar.

## Wat waarmee overeenkomt

| In Live | In LYNX SHARE |
|---|---|
| Session-weergave | Het clipraster van de Clipstart-lay-out |
| Arrangement-weergave | De Playlist |
| Tracks | Playlist-tracks, de kolommen van het clipraster |
| Scenes | Scenes, de rijen van het clipraster. Een scene kan bij het starten het tempo instellen |
| Startkwantisering | `Globaal`, `Geen`, 8 maten tot 1 maat, of een nootwaarde van 1/2 tot 1/32, desgewenst per clip |
| Startmodi | `Trigger`, `Gate`, `Wisselen` en `Herhalen` |
| Follow actions | Actie A en Actie B, elk met een kans |
| Clip-stopknoppen | Een leeg slot kan een stopknop hebben |
| Terug naar Arrangement | `Terug naar Playlist` |
| Warp-modi | `Tellen`, `Tonen`, `Textuur`, `Re-Pitch`, `Complex` en `Complex Pro` in de clipweergave van de Clipstart-lay-out; zie [Stretch- en warpmodi](/wiki/stretch-and-warp-modes/) |
| Simpler, Sampler en drum racks | Samplers van LYNX SHARE |
| `.als`-set | `.lynx`-projectbestand |

## Het clipraster

Een slot bevat een patternclip of een audioclip.

- Een track speelt één clip tegelijk. Een gestarte clip vervangt de clip die speelt.
- Een start wacht op de volgende stap van de startkwantisering.
- `Legato` start de nieuwe clip op de positie die de vervangen clip had bereikt. `Loop` geldt per clip.
- Scenes kunnen worden ingevoegd, verwijderd en hernoemd.
- Een track die een clip heeft gestart, blijft stil in de Playlist totdat je op `Terug naar Playlist` drukt. Een optie geeft tracks terug wanneer het transport stopt.

Follow actions lopen af na een aantal maten of doorgangen van de clip. De acties zijn `Geen actie`, `Stop`, `Opnieuw afspelen`, `Vorige`, `Volgende`, `Eerste`, `Laatste`, `Willekeurig` en `Overig`. Een schakelaar zet follow actions voor het hele raster aan of uit.

Selecteer meerdere clips en kies `Vervolgactieketen maken` in hun menu (`Ctrl+Shift+Enter`), zoals in Live: elke clip speelt één keer en gaat door naar de volgende, en de laatste springt terug naar de eerste. Audio die in het raster of de Playlist van de Clipstart-lay-out wordt neergezet, wordt gewarpt naar het tempo van het project (`Audio die in de Clip-launch-indeling wordt gesleept volgt het tempo` bij de LYNX-extra's).

## Wat uit een .als wordt geïmporteerd

- MIDI-, audio-, groeps- en returntracks, tempo, maatsoort, locators, de loop, mixerinstellingen (volume, pan, mute, solo, sends) en hun automatisering.
- VST2- en VST3-plugins met hun staat, als dezelfde plugin is geïnstalleerd. Zie [Plugins van derden](/wiki/plugins/).
- Session-clips en scenes, in het clipraster, met hun startmodus, kwantisering, legato, loop, follow actions en stopknoppen. Om ze in plaats daarvan op de Playlist te zetten, één sectie per scene, wijzig je `Sessieclips uit Live-sets` in `Opties › Algemene instellingen...`.
- MIDI-clipenveloppen (de clipautomatisering van Live), als eventbanen van het pattern van de clip. Enveloppen van devices die niet worden omgezet staan in het rapport.
- De noten buiten de grenzen van een clip. Een clip die één keer speelt behoudt ze, zodat ze terugkomen als je de grenzen verplaatst en als de set opnieuw wordt geëxporteerd.
- Warpmarkers.

## Een .als exporteren

1. Kies `Bestand › Exporteren › Ableton Live-set (.als)...`.
2. Kies onder `Opslaan voor` `Live 12` of `Live 11 (opent ook in Live 12)`.
3. Kopieer de samples onder `Samples` naar de projectmap van de set, of verwijs ernaar waar ze staan.
4. Kies een map. De set wordt opgeslagen als `<name> Project/<name>.als`.

| Geschreven | Niet geschreven |
|---|---|
| Een MIDI-track per kanaal, met de noten als MIDI-clips | De eigen instrumenten en effecten van LYNX SHARE, behalve Helix, dat Wavetable wordt. Hun tracks en noten blijven behouden |
| Audiotracks met stretch, transpositie, gain, fades en warpmodus | Automatisering van effectparameters |
| Groepen, returns en sends | Routes van insert naar insert |
| VST2- en VST3-plugins met hun staat | |
| Markers, en automatisering van volume, pan en tempo | |
| MIDI-clipenveloppen van het volume, de pan en de sends van de track | |
| Het clipraster als Session-clips en scenes, racks en Drum Racks | |

Een rapport na de export toont wat is weggelaten.

## De devices van Live en wat ze worden

Wanneer je een `.als`-set opent, wordt elk Live-device in deze tabel opgezocht. De instellingen en automatisering van het device komen mee waar de tabel dat zegt; het importrapport toont wat is weggelaten.

| Live-device | Wordt in LYNX SHARE |
|---|---|
| Simpler, Sampler | Een Sampler-kanaal, met zijn zones, enveloppen, filter en loop |
| Drum Rack, Instrument Rack, Audio Effect Rack | Het Drum Rack, Instrument Rack en Audio Effect Rack, met ketens en macro's |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | De ingebouwde Synth |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3 banden) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay, Echo | Echoform |
| Grain Delay | Echoform in Pitch-modus |
| Reverb | Atrium |
| Hybrid Reverb | Een Audio Effect Rack gebouwd uit Atrium (Halo voor Shimmer), Fruity Convolver, Facet EQ en Utility |
| Compressor | Crest Compressor (Sentry Gate in Expand-modus) |
| Glue Compressor | Crest Compressor, Bus-stijl |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (benaderd) |
| Cabinet | Facet EQ (benaderd) |
| Pedal, Dynamic Tube | Ember Saturator (benaderd) |
| Drum Buss | Anvil Bus |
| Roar | Een Audio Effect Rack gebouwd uit Ember Saturator of Lo-fi, Filter, Facet EQ, Crest Compressor en Utility |
| Auto Filter, Auto Filter Legacy | Filter, met een Peak Controller voor zijn LFO of envelope follower |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (benaderd) |
| Auto Pan Legacy | Auto-pan, wanneer het als panner wordt gebruikt |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger of Orbit (Doubler), afhankelijk van de modus |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | Een lege Edison, of een gemute Utility |
| Arpeggiator | De arpeggiator van het kanaal |
| Chord, Pitch, Velocity, Note Length | Verwerkt in de noten van de clips |
| MIDI Effect Rack | Zijn devices zoals op de track, of verwerkt in de noten |
| VST-, VST3- en AU-plugins | Dezelfde plugin, met zijn opgeslagen staat |

Deze Live-devices hebben nog geen tegenhanger. Ze worden weggelaten en het importrapport toont ze: Analog, Electric, Tension, Collision, Impulse, Drum Sampler, External Instrument, Beat Repeat, Vocoder, Auto Shift, Shifter, Resonators, Redux Legacy, Filter Delay, Tuner, External Audio Effect, de oude Phaser, Flanger en Frequency Shifter, de MIDI-effecten Scale, Random en CC Control, en Max for Live-devices. Een instrument dat wordt weggelaten laat zijn track achter met de ingebouwde Synth, zodat de noten nog steeds klinken.

## Goed om te weten

- Veel eigen devices van Live komen binnen als die van LYNX SHARE, met hun instellingen en automatisering: EQ Eight, EQ Three, Channel EQ, Compressor, Glue Compressor, Multiband Dynamics, Limiter, Gate, Utility, Reverb, Hybrid Reverb, Delay, Echo, Grain Delay, Auto Filter, Saturator, Overdrive, Roar, Erosion, Vinyl Distortion, Corpus, Chorus-Ensemble, Redux, Auto Pan, Drum Buss, Spectral Time, Spectral Resonator, Looper, Simpler, Sampler, Drift, Operator, Wavetable en Meld, en, benaderd, Amp, Cabinet, Pedal, Dynamic Tube, Auto Pan-Tremolo en Phaser-Flanger. De andere worden weggelaten en vermeld in het importrapport.
- Instrument- en Audio Effect Racks komen binnen met hun ketens, zones en macro's, en een Drum Rack wordt het Drum Rack van LYNX SHARE. De Arpeggiator van Live wordt de arpeggiator van het kanaal. Pitch, Velocity, Chord, Note Length en MIDI Effect Racks worden in de noten verwerkt.
- Het importrapport toont wat is weggelaten.
- In de Device View toont een rack de devices van zijn ketens inline, en de Macro Map-modus (de `Map`-knoppen van het rack) geeft een deviceparameter aan een macro, zoals in Live.
- De Session-mixer heeft de Solo / Cue-schakelaar van Live, met een `Cue Out` voor je koptelefoon en een `Cue-volume`.
- Live knipt overlappende audioclips in een geëxporteerde set bij.
- Warpmarkers uit een Live-set blijven bij het importeren behouden en worden bij het exporteren teruggeschreven.

## Gerelateerd

- [Playlist](/wiki/playlist/)
- [Lay-outs](/wiki/layouts/)
- [Projecten importeren](/wiki/importing-projects/)
- [Bestandsformaten](/wiki/file-formats/)
- [Twee werkwijzen in één programma](/why/#workflows)
- [Leren: tutorials](/learn/)
