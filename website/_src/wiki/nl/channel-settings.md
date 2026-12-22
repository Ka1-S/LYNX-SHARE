---
source: 9984128a33
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Elk kanaal in de [Channel Rack](/wiki/channel-rack/) heeft een instellingenvenster. Een strook bovenaan bevat de eigen bediening van het kanaal. De tabs links van de strook kiezen een pagina: de pagina van het instrument, `Envelope- / instrumentinstellingen` voor de Sampler en de synth, en `Diverse functies`, de moersleutelpagina. Elk kanaal heeft één venster. De titel is de naam van het kanaal met zijn Mixer-insert tussen haakjes.

## Openen

- Klik op de naamknop van het kanaal in de Channel Rack. Klik er nogmaals op om het venster te sluiten.
- Klik met rechts op de naam van het kanaal. Een Sampler-kanaal heeft `Sampler-instellingen (pitch, envelope, reverse)...`, de synth heeft `Synth-instellingen (oscillators, envelope, filter)...` en andere kanalen met een venster hebben `Kanaalinstellingen...`.
- `Diverse functies (polyfonie, cut-groepen, arpeggiator)...` in hetzelfde menu opent het venster op de pagina `Diverse functies`. Dit werkt voor elk kanaal.
- Zet een sample op de rack: het venster van het nieuwe kanaal opent. Houd `Alt` ingedrukt tijdens het neerzetten om het gesloten te laten.

Een kanaal met een gehoste plugin opent in plaats daarvan het eigen venster van de plugin. Voor zo'n kanaal opent `Diverse functies...` een venster met alleen de pagina `Diverse functies`.

`Beeld › Alle kanaaleditors uitlijnen` (`Shift+F12`) verplaatst elk geopend kanaalvenster naar de plek van het venster met focus. In de indelingen Clip-launch en Simple staat het item onder `Beeld › Vensters en hulpmiddelen`.

## De kopstrook

| Onderdeel | Wat het doet |
|---|---|
| `AAN` | Kanaal aan of uit (mute) |
| `PAN` | De panning van het kanaal |
| `VOL` | Het volume van het kanaal |
| `PITCH` | Stemt het kanaal af binnen het bereik dat RANGE instelt. De waarde staat in cents |
| `BEREIK` | Hoeveel halve tonen de knop PITCH in beide richtingen reikt, 0 tot 48. De standaard is 2 |
| `TRACK` | De Mixer-insert waarlangs het kanaal speelt. Sleep of gebruik het wiel om een andere te kiezen. Dubbelklikken toont die insert in de [Mixer](/wiki/mixer/). Het rechtsklikmenu heeft `Aan vrije mixertrack toewijzen` |

Klik met rechts op een knop voor het waardemenu. PAN, VOL en PITCH kunnen worden geautomatiseerd. Houd de muis boven een tab om de naam te zien.

## De titelbalk van het venster

Als het venster in het hoofdvenster is gedockt, heeft de titelbalk meer knoppen:

| Onderdeel | Wat het doet |
|---|---|
| ▸ (`Pluginmenu`) | Het menu van het kanaal: `Piano Roll`, `Vervangen`, `Verwijderen...`, de presets, `Naam, kleur en pictogram...`, `Kleur wijzigen...`, `Willekeurige kleur`, `Schaling` en `Losgemaakt`. Items die het venster niet kan uitvoeren zijn grijs. De kolom `Kanaal` heeft `Kanaalstatus opslaan als...`, `Kanaalstatussen bladeren` en `Naar vrije mixertrack leiden` (`Ctrl+L`) |
| Tandwiel (`Koptekst tonen / verbergen`) | Verbergt of toont de kopstrook. Het venster van elk kanaal onthoudt de keuze |
| `-` (`Inklappen tot titelbalk`) | Verkleint het venster tot de titelbalk. Klik er nogmaals op voor het hele venster. Het venster opent de volgende keer op dezelfde manier |
| Presetnaam en pijlen | Getoond bij instrumenten met presets. Klik op de naam voor de lijst, of stap met de pijlen |

Klik met rechts op de titelbalk om het kanaal een andere naam te geven. `Schaling` stelt de grootte van het venster in: `Host` of een percentage. De grootte wordt met het project opgeslagen.

`Losgemaakt` toont of het venster los zweeft in plaats van gedockt te zijn. Het wordt bepaald door `Alle nieuwe plug-ins losmaken` in de [Instellingen](/wiki/settings/).

## De pagina's

| Tab | Getoond bij | Wat erin zit |
|---|---|---|
| `Sample-instellingen` | Sampler-kanalen en audioclip-kanalen | De sample en hoe die afspeelt (zie hieronder) |
| `Plugin-editor` | Andere ingebouwde instrumenten | De eigen instellingen van het instrument |
| `Envelope- / instrumentinstellingen` | De Sampler en de synth | De filter- en pitch-enveloppen en de LFO's |
| `Pluginopties` | Fruity Slicer en enkele andere FL-engines, in plaats van `Envelope- / instrumentinstellingen` | De enveloppen en LFO's van de stem (Panning, Volume, Mod X, Mod Y, Pitch) en het filter |
| `Modulatiematrix` | Braid | Welke envelope-, LFO- of MIDI-bron welke knoppen van Braid beweegt, en hoeveel |
| `Diverse functies` | Elk kanaal | Niveaus, polyfonie, tijd, tracking, cut groups, arpeggiator, echo delay |

Het venster van de Sampler behoudt op al zijn tabs dezelfde grootte. Andere vensters nemen de grootte aan van de tab die ze tonen.

## De pagina Sample

| Onderdeel | Wat het doet |
|---|---|
| Rij `Bestand` | De knop Load (`Samplebestand laden... / Samplegeschiedenis`), `Sample in de browser lokaliseren` en `Sample verwijderen` |
| `Inhoud` | De laadopties van FL, bewaard voor FL-projecten, en de `Declick-modus` |
| `Afspelen` | `Startverschuiving`, de loop `Begin` en `End`, `Looppunten gebruiken` en `Pingpong-loop` |
| `Time-stretching` | `Pitch`, `Mul`, `Tijd` en het vak `Modus`. Zie [Stretch- en warpmodi](/wiki/stretch-and-warp-modes/) |
| `Vooraf berekende effecten` | `DC-offset verwijderen`, `Normaliseren`, `Reverse`, `Polariteit omkeren`, `Stereo-overgang`, `Stereo omwisselen` en de knoppen `Smp-start`, `Lengte`, `In`, `Out`, `Crossfade` en `Trimmen` |
| Golfvorm | Klik erop om de sample te beluisteren. Het wiel zoomt. Sleep de startmarkering en de looplijnen. Klik met rechts voor het menu, met `Herladen`, `Opslaan als...`, `Bestand lokaliseren` en `Bewerken in de audio-editor` |

Een sample uit de [Browser](/wiki/browser/) op de golfvorm zetten vervangt de sample van het kanaal.

### LYNX-extra's

Onder de golfvorm bevat de groep `LYNX-extra's` de Sampler-bediening waarvoor de pagina van FL Studio geen plek heeft: `Gain`, `Attack`, `Decay`, `Sustain`, `Release`, `Cutoff`, `Resonantie`, het filtertype (`Low-pass`, `Banddoorlaat`, `High-pass`, `Notch`), `Kapt zichzelf af` (een nieuwe noot kapt de vorige af, handig voor hi-hats en 808's), `Porta` en `Modulatie (envelopes en LFO's)...`.

Het kanaal van een audioclip heeft geen groep `Afspelen` en geen LYNX-extra's, omdat een Playlist-clip zijn hele sample afspeelt.

## De pagina Misc

| Sectie | Wat erin zit |
|---|---|
| `Niveauaanpassing` | Verschuivingen bovenop de waarden van de kopstrook: `Pan`, `Vol`, `Mod X`, `Mod Y` |
| `Polyfonie` | `Max` (het grootste aantal noten tegelijk), `Slide` (de glijtijd), `Porta` en `Mono` |
| `Tijd` | `Gate` (lange noten worden tot deze lengte afgekapt), `Shift` (vertraagt de noten, tot één step), `Swing` en `Volledige porta` |
| `Tracking` | `Vol` of `Toonsoort`, daarna `Pan`, `Mod X`, `Mod Y` en `Midden`: hoe de velocity of toets van de noot deze beweegt |
| `Groep` | Twee getalvakken, `Kapt` (de groep die door dit kanaal wordt afgekapt) en `Door` (de groep die dit kanaal afkapt), en `Kapt zichzelf af`. Een noot van dit kanaal stopt de kanalen waarvan het vak `Door` de groep uit zijn vak `Kapt` bevat. `Kapt zichzelf af` is dezelfde schakelaar als `Kapt zichzelf af` op de pagina Sample |
| `Arpeggiator` | Zes richtingsknoppen in de titel van de sectie (`Uit`, `Up`, `Down`, `Omhoog en omlaag`, `Omhoog en omlaag (sticky)`, `Willekeurig`), de knoppen `Tijd` (steptijd) en `Gate`, de getalvakken `Bereik` en `Herhalen`, `Slide` en de lijst `Akkoord` |
| `Echo-delay / fat-modus` | `Feed`, `Pan`, `Mod X`, `Mod Y`, `Pitch`, `Tijd`, `Echo's`, `Ping-pong` en `Fat-modus` |
| `Grondtoon` | `Reset` (naar C5), `Hoofdpitch inschakelen`, `Toevoegen aan toets`, de schuifregelaar `Fijnstemming` (vanuit het midden) en een toetsenbord om de grondnoot te kiezen |

## Zie ook

- [Channel Rack](/wiki/channel-rack/)
- [Stretch- en warpmodi](/wiki/stretch-and-warp-modes/)
- [Audio-editor](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
