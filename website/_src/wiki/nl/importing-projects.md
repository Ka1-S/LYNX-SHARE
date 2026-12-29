---
source: 24c6b0d901
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
`Bestand › Openen...` (`Ctrl+O`) opent de eigen `.lynx`-projecten van LYNX SHARE en ook `.flp`-, `.als`-, `.flm`-, `.dawproject`-, `.band`-, `.blx`-, `.mmp`-, `.mmpz`-, `.mid`-, `.zip`-bestanden en trackermodules (`.mod`, `.xm`, `.s3m`, `.it`). Een project uit een ander programma is een import: het wordt een nieuw, niet-opgeslagen LYNX SHARE-project, en het originele bestand wordt nooit overschreven.

## Een project uit een ander programma openen

1. Kies `Bestand › Openen...` en selecteer het `.flp`-, `.als`-, `.flm`-, `.dawproject`-, `.band`-, `.blx`-, `.mmp`-, `.mmpz`-, `.mid`-, `.zip`-bestand of de trackermodule (`.mod`, `.xm`, `.s3m`, `.it`).
2. Wacht terwijl LYNX SHARE de plugins en samples van het project zoekt.
3. Als iets niet is gevonden, opent het venster `Ontbrekende bestanden`. Wijs het naar je samples, of sluit het.
4. De titelbalk toont nu waar het project vandaan komt, bijvoorbeeld "(imported from FL Studio)".
5. Kies `Bestand › Opslaan`. LYNX SHARE vraagt waar een `.lynx`-bestand moet komen.

## Wat wordt overgenomen

| Formaat | Omgezet | Niet omgezet |
|---|---|---|
| `.flp` (FL Studio) | Kanalen, samples, patterns, slide- en portanoten, elk arrangement, markers, wijzigingen van de maatsoort, automatisering, controllerkoppelingen, de Mixer met routing, sidechains, track-EQ en native effecten | FLEX-packs zijn versleuteld en worden nooit geopend. Een FLEX-kanaal krijgt een synthpatch die op de naam van de preset wordt gekozen |
| `.als` (Live 11 en 12) | MIDI-, audio-, groeps- en returntracks, tempo, maatsoort, locators, de loop, volume, pan, mute, solo en sends met hun automatisering, Session-clips en scènes, warpmarkers, racks en Drum Racks, en veel eigen devices van Live (EQ Eight, Compressor, Glue Compressor, Reverb, Hybrid Reverb, Delay, Grain Delay, Auto Filter, Saturator, Roar, Utility, Simpler, Drift, Operator, Wavetable en meer) als die van LYNX SHARE | Devices van Live zonder equivalent in LYNX SHARE (Amp, Cabinet, Beat Repeat, Vocoder en andere) worden weggelaten en vermeld |
| `.flm` (FL Studio Mobile) | Tempo, maatsoort, één mixer-insert per kanaal, één Playlist-track per baan, patterns, audioclips met offset en pitch, drumkits, DW Sampler en `.dwp`-programma's, de Slicer, MiniSynth, Transistor Bass, 3x Osc, GMSynth en SuperSaw, de effecten, de automatisering en de akkoordensets | Andere FLM-generators spelen de ingebouwde synth |
| `.dawproject` (Bitwig Studio, Studio One, Cubase en andere apps) | Tracks, mappen, clips, noten, audio met zijn warpmarkers, automatisering, tempo, markers, de mixer met sends, scènes in het clipraster, en VST3-, VST2- en CLAP-plugins met hun staat. De EQ, compressor, gate en limiter van het formaat worden die van LYNX SHARE | Noteneffecten, expressies per noot en de eigen devices van de andere app staan in het importrapport |
| `.band` (GarageBand 10, GarageBand voor iOS) | Tracks, MIDI- en audioregio's, tempo, maatsoort, toonsoort, secties als markers, niveau, pan en mute, als tracks van de Eenvoudige lay-out. Sampler-instrumenten die in GarageBand voor iOS zijn gemaakt | Instrumenttracks spelen de ingebouwde synth en drums. Drummer-regio's, take-mappen en tempowijzigingen worden vermeld. Projecten van GarageBand 11 en ouder zijn niet leesbaar |
| `.blx` (BandLab) | Tracks, MIDI- en audioregio's met hun loops, tempo, maatsoort, toonsoort, volume, pan en mute, volume- en panautomatisering en de gebruikelijke effecten, als tracks van de Eenvoudige lay-out | Instrumenttracks spelen de ingebouwde synth en drums. Andere effecten en de Mastering-preset worden weggelaten en vermeld. Alleen getest op verzonnen projecten |
| `.mid` | Noten, maatsoorten en elke tempowijziging | Een MIDI-bestand bevat geen geluiden: kanalen krijgen de LYNX SHARE-synth of een MIDI Out-kanaal |
| `.mmp`, `.mmpz` (LMMS 1.2 en 1.3) | Song Editor-tracks en patterns, de Beat/Bassline-editor als patterns, sampletracks, automatisering van volume, pan, pitch, mixerniveaus en tempo, de FX-mixer met sends; TripleOscillator op 3x Osc, AudioFileProcessor op de Sampler, Kicker op LYNX Kick, Sf2 Player op LYNX Soundfont, VeSTige als de VST-plugin | Andere instrumenten worden lege Sampler-kanalen; LADSPA-effecten, de meeste LMMS-effecten, DrumSynth-samples, controllers en pitchbends van noten staan in het importrapport |
| `.mod`, `.xm`, `.s3m`, `.it` (trackermodules) | Instrumenten als Sampler-kanalen met hun samples, patterns, de volgordelijst als de Playlist, snelheid en tempo, notenvolume, pan, delay en cut; volume- en panwijzigingen als events van het kanaal (MOD en XM), en slides, vibrato, arpeggio's en toonhoogte-envelopes als toonhoogtecurves van de noten | Andere effecten en instrument-envelopes worden geteld in het importrapport. `Beeld › Tracker` bewerkt de noten op trackermanier |
| `.zip` | Het gezipte looppakket van FL Studio, of een project dat met zijn samples is geëxporteerd: uitgepakt in een eigen map, waarna het project erin opent met zijn samples | |

Plugins van derden in VST2-, VST3- en CLAP-formaat in een `.flp` of een `.dawproject`, en VST2- en VST3-plugins in een `.als`, laden met hun opgeslagen staat als dezelfde plugin op je computer is geïnstalleerd.

## De eigen plugins van FL Studio

De generators en effecten van FL Studio worden niet geladen. LYNX SHARE leest hun opgeslagen instellingen en speelt ze af op engines die het heeft nagebouwd. Elke engine heeft een kwaliteitsniveau, van `Exact` (bitidentiek aan het origineel bij elke geteste staat) tot `Placeholder` (de instellingen blijven bewaard, maar de plugin is stil of laat audio ongewijzigd door). De niveaus worden uitgelegd in [Overstappen van FL Studio](/wiki/coming-from-fl-studio/).

Een `.flp` openen werkt zonder dat FL Studio is geïnstalleerd. Sommige engines hebben golven, samples of impulsen nodig die tijdens het draaien uit je eigen FL Studio-installatie worden gelezen.

Een `.flp` die de "FL Studio Mobile Rack" van FL Studio gebruikt (het "Save as FLP" van FL Studio Mobile schrijft er één per instrumenttrack) speelt zijn instrument en effecten op dezelfde engines als een `.flm`, en het effect "FL Studio Mobile Rack FX" ook. Een rack met een drumkit of meerdere instrumenten speelt nog steeds de ingebouwde synth.

## Fabrieksgeluiden van FL Studio Mobile

De fabrieksgeluiden die een `.flm` gebruikt (drumkits, DirectWave-programma's, SoundFonts, de golven van GMSynth) behoren bij FL Studio Mobile en worden nooit met LYNX SHARE meegeleverd. LYNX SHARE zoekt ze in je eigen kopie van de map `Resources` van de app: voeg die toe onder `Instellingen › Bestanden › FL Studio Mobile-bronnen` (de map erboven kiezen, of een FL Studio-installatiemap, werkt ook). De installatie van FL Studio bevat er maar een deel van en wordt na je mappen doorzocht. Bestanden die nog ontbreken, staan in het venster Missing files.

## Ontbrekende samples

![Het venster Missing files op de tab Samples: gevonden bestanden in groen, ontbrekende in amber, met Search folder, Locate en Skip](/assets/img/wiki/missing-files.webp)

De tab `Samples` toont elke sample die niet is gevonden, met het opgeslagen pad en wat hem gebruikt.

| Commando | Wat het doet |
|---|---|
| `Map doorzoeken...` | Doorzoekt een map en de submappen ervan naar alle ontbrekende samples |
| `Lokaliseren...` | Vraagt waar één sample staat. Andere samples in dezelfde map worden ook opgepikt |
| `Overslaan` | Laat de sample weg. Het kanaal ervan blijft stil |

`Toepassen` gebruikt de bestanden die zijn gevonden.

De tab `Automatisch gevonden` toont bestanden die LYNX SHARE zelf in een andere map heeft gevonden. Sla het project op om de nieuwe plekken te bewaren.

## Als samples ontbreken

Een project wijst naar zijn samples met hun pad. Als je een project naar een andere schijf of computer verplaatst, kloppen die paden mogelijk niet meer. LYNX SHARE probeert dit zelf te herstellen en vertelt je wat er overblijft.

### Waar het zoekt

Als een `.lynx`-project opent, wordt elke sample die niet op zijn opgeslagen pad staat op bestandsnaam gezocht, in deze volgorde, te beginnen bij de eigen map van het project:

1. de projectmap zelf,
2. `samples`, daarna `Samples`,
3. `Audio`,
4. `Audio/Recorded`.

Een sample die met een pad relatief aan het project is opgeslagen, wordt uit de projectmap gehaald. De eerste treffer wint.

Als er nog iets ontbreekt, opent het venster `Ontbrekende bestanden`. Dat zoekt dan, zonder te vragen, in:

- de map van het project, en de map van een geïmporteerde `.flp`,
- de mappen die je eerder hebt doorzocht, als `De mappen onthouden die ik doorzoek` was aangevinkt,
- de mappen van `Opties › Bestandsinstellingen (zoekmappen)...` (`Zoekmappen voor ontbrekende samples` en `Browsermappen`), elk met hun submappen.

Bestanden die zo worden gevonden verschijnen op de tab `Automatisch gevonden`. Er verandert niets in het project totdat je op `Toepassen` klikt, of totdat de bestanden bij het openen worden gevonden: dan hoef je alleen op te slaan.

Er wordt op bestandsnaam gezocht. Als twee verschillende bestanden dezelfde naam hebben, controleer dan of het juiste is gevonden.

### Wat te doen met de rest

- `Map doorzoeken...` doorzoekt één map en de submappen ervan naar alles wat ontbreekt. `Stop` beëindigt de zoekactie.
- `Lokaliseren...` vraagt waar één sample staat. Andere ontbrekende samples in dezelfde map worden ook opgepikt.
- `Overslaan` laat een sample weg. Het kanaal ervan blijft stil.
- `Toepassen` gebruikt wat is gevonden, `Sluiten zonder wijzigingen` laat alles zoals het was. `Help › Ontbrekende bestanden...` opent het venster later opnieuw.

### Houd een project bij elkaar

Zodra de samples zijn gevonden, kopieert `Bestand › Alles verzamelen en opslaan` elk bestand dat buiten de map van het project ligt naar `Samples/Imported` erin, wijst het project naar de kopieën en slaat op. Bestanden die al in de map van het project staan, blijven waar ze zijn, en bestanden die niet op deze computer staan, worden vermeld als weggelaten. Als het project nog nooit is opgeslagen, vraagt LYNX SHARE eerst waar het moet worden opgeslagen. `Bestand › Altijd verzamelen en opslaan` doet hetzelfde bij elke keer opslaan.

Doe dit voordat je een project verplaatst: de map bevat dan alles wat het nodig heeft.

### Gerelateerd

- [Instellingen](/wiki/settings/)
- [Opslaan, versies en back-ups](/learn/save-backups/)

## Ontbrekende plugins

LYNX SHARE zoekt elke plugin van derden op identificatie, dan op bestand, dan op naam. Een project dat met de VST2 is opgeslagen, opent met de VST3 van hetzelfde product en andersom, maar dan met standaardinstellingen.

Als een effect niet is geïnstalleerd, neemt een LYNX SHARE-effect met dezelfde rol het slot over: een reverb voor een reverb, een compressor voor een compressor.

- Het slot toont de naam van de originele plugin met een LYNX SHARE-badge.
- Waar de opgeslagen staat gelezen kan worden, worden de instellingen vertaald. Anders begint de vervanger met een standaardpreset. De tabel met producten, hun vervangers en wat per product wordt vertaald staat in [PLUGIN_FALLBACK.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/PLUGIN_FALLBACK.md).
- Automatisering van de parameters van het origineel blijft bewaard, maar stuurt de vervanger niet aan.
- De verwijzing naar en de staat van de originele plugin blijven in het project. Zodra de plugin is geïnstalleerd, opent het project er weer mee.
- `Alle LYNX-SHARE-vervangers van dit project bypassen`, in het rechtsklikmenu van een slot met een vervanger, zet ze allemaal tegelijk uit.

De schakelaar is `Ontbrekende plugins vervangen door LYNX-SHARE-equivalenten` in `Opties › Algemene instellingen...`, standaard aan. Staat hij uit, dan wordt het slot van een ontbrekend effect weggelaten uit de mixer. Een ontbrekend instrument wordt niet vervangen. Het wordt een ingebouwde synth met een preset die op de naam van het kanaal wordt gekozen.

Om de echte plugin terug te krijgen, installeer je hem, kies je `Opties › Plugins scannen` en open je het project opnieuw.

## MIDI-bestanden

![Het venster Import MIDI data: tracks, kanalen, kanaaltype en opties](/assets/img/wiki/midi-import-dialog.webp)

`Bestand › Openen...` maakt van een MIDI-bestand een nieuw project. `Bestand › Importeren › MIDI-bestand...` opent eerst het venster `MIDI-gegevens importeren`, waar je kiest wat je binnenhaalt.

| Instelling | Wat het doet |
|---|---|
| `Welke tracks importeren?` | Alle tracks, of één |
| `Welke kanalen importeren?` | Klik op een MIDI-kanaal om het weg te laten. Rechtsklikken houdt alleen dat kanaal |
| `Kanaaltype` | `LYNX-SHARE-synth` of `MIDI Out` |
| `Nieuw project starten` | Begint een leeg project. Uit: voegt toe aan het geopende project |
| `Eén kanaal per track maken` | Uit: één kanaal per MIDI-kanaal |
| `Mixertracks instellen voor nieuwe kanalen` | Routeert de nieuwe kanalen naar opeenvolgende mixer-inserts |
| `Maatsoorten importeren` | De maatsoort van het bestand wordt die van het project |

`Ctrl+M` in de [Piano Roll](/wiki/piano-roll/) importeert een MIDI-bestand in het huidige kanaal.

## Tracks uit een ander project importeren

`Bestand › Importeren › Tracks uit een ander project...` haalt tracks van een ander project in het geopende project, zonder het te sluiten. Het leest elk formaat dat `Bestand › Openen...` leest.

1. Kies het project. Een venster toont de Playlist-tracks en wat elk bevat.
2. Vink de gewenste tracks aan.
3. Kies of `Met mixerinserts en effecten` en `Met automatisering` meekomen, en `Plaatsen bij` het begin van het nummer of het begin van de tijdselectie.
4. Klik om te importeren. De nieuwe tracks, kanalen, patterns en inserts komen als één stap binnen, zodat één keer ongedaan maken ze allemaal terugneemt.

## Goed om te weten

- `Help › Ontbrekende bestanden...` opent het venster later opnieuw. `Help › Laatste projectimportrapport` toont wat is benaderd, weggelaten of niet geïnstalleerd.
- Session-clips van een Live-set komen in het clipraster van de Clipstart-lay-out. `Sessieclips uit Live-sets` in `Opties › Algemene instellingen...` zet ze in plaats daarvan op de Playlist.

## Gerelateerd

- [Bestandsformaten](/wiki/file-formats/)
- [Overstappen van FL Studio](/wiki/coming-from-fl-studio/)
- [Overstappen van Ableton Live](/wiki/coming-from-ableton/)
- [Plugins](/wiki/plugins/)
- [Exporteren](/wiki/exporting/)
