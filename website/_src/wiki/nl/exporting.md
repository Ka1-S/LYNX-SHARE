---
source: d6e920a0fe
review: export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
![Het exportvenster met WAV gekozen: bereik, staart en bestanden links, formaat rechts, mixopties eronder](/assets/img/wiki/export.webp)

Alles wat LYNX SHARE verlaat gaat via `Bestand › Exporteren`. De audioformaten (WAV, MP3, OGG, FLAC, AIFF en M4A) delen één exportvenster. MIDI, FL Studio-projecten, Ableton Live-sets, DAWproject-bestanden en gezipte projecten hebben eigen items in hetzelfde menu. Het formaat `MID` in het exportvenster schrijft de noten als MIDI-bestand, alleen of naast de audio (`Ook opslaan`), en `Bestand › Exporteren › MIDI-bestand...` opent het venster met `MID` gekozen.

## Het nummer als WAV exporteren

1. Kies `Bestand › Exporteren › Wave-bestand...`.
2. Laat `Bereik` op `Song (Playlist)` staan en `Bestanden` op `Eén bestand (de mix)`.
3. Kies een `Bitdiepte`: 16 bits, 24 bits of 32 bits (float).
4. Zet `Staart` op `Rest laten staan`, zodat reverbs en releases na de laatste maat uitklinken.
5. Klik op `Exporteren...`, kies een naam en een map en wacht op het renderen.
6. Als het klaar is, meldt LYNX SHARE waar het bestand staat en wat het piekniveau is.

`Ctrl+R` opent het venster met het formaat dat je het laatst exporteerde. `Ctrl+Shift+R` opent het op MP3.

## Wat er gerenderd wordt

| Instelling | Wat het doet |
|---|---|
| `Bereik` | `Song (Playlist)`, `Huidig pattern` of `Playlist-selectie` |
| `Afspelen` | Hoe vaak het bereik in het bestand afspeelt, van `Eén keer` tot 16 keer |
| `Staart` | `Rest afknippen` stopt precies aan het einde. `Rest laten staan` laat het geluid uitklinken. `Rest omslaan` mengt de staart door in het begin, voor loops |
| `Langste staart` | 3, 6, 12 of 30 seconden. De staart stopt eerder als het geluid is weggestorven |
| `Bestanden` | Eén bestand, of stems (zie hieronder) |

## Uitvoerformaat

De knoppen kiezen het formaat. M4A is er alleen als het systeem een AAC-encoder heeft: op Windows en macOS, niet op Linux. Met `Ook opslaan` schrijf je andere formaten uit dezelfde render, met dezelfde naam.

| Formaat | Opties |
|---|---|
| WAV | `Bitdiepte`: 16 bits, 24 bits of 32 bits (float). `Dither`: `Uit`, `TPDF` of `TPDF + noise shaping` |
| MP3 | `Bitrate`, constant |
| OGG | Bitrate |
| FLAC | `Bitdiepte`, `Compressie` van `0 (snelst)` tot `8 (kleinst)`, `Dither`. Verliesvrij op elk niveau |
| AIFF | `Bitdiepte`: 16 bits of 24 bits. `Dither` |
| M4A | `Bitrate`: 96, 128, 160 of 192 kbps. AAC, geschreven door de encoder van het systeem |

`Samplefrequentie` en `Kanalen` gelden voor elk formaat. `Kanalen` is `Stereo`, `Mono (beide kanten gemixt)`, `Mono (alleen links)` of `Mono (alleen rechts)`.

## Mixopties

| Instelling | Wat het doet |
|---|---|
| `Normaliseren (piek naar 0 dB)` | Verhoogt of verlaagt het hele bestand zodat de luidste piek de volle schaal haalt |
| `Master-effecten` | Uit: de effecten van de Master-insert worden gebypasst |
| `Insert-effecten` | Uit: de effecten van de andere inserts worden gebypasst |
| `HQ voor alle plugins` | Plugins gebruiken hun renderkwaliteit. Uit: de export gebruikt de afspeelkwaliteit |
| `Plugin opwarmen` | Plugins van derden verwerken een moment stilte voordat de export begint |
| `Max. polyfonie uitschakelen` | Heft de stemlimiet van de kanalen op, zodat geen enkele noot wordt afgekapt |
| `PDC-stilte wegknippen` | Verwijdert de stilte die de latentiecompensatie van plugins aan het begin toevoegt |
| `Tempo-informatie`, `Loopmarkeringen`, `Playlistmarkeringen` | Alleen WAV: slaan het tempo, de loop en de markers van de Playlist op in het bestand |
| `Bestand(en) tonen na voltooiing` | Opent de bestandsbeheerder op het resultaat |

## Exportkwaliteit: wat anders kan klinken dan het afspelen

Een export rendert sneller dan realtime, en met `HQ voor alle plugins` aan (standaard) schakelen een paar ingebouwde plugins naar een fijnere rendermodus, zoals in FL Studio. Het bestand kan dan iets anders klinken dan wat je tijdens het afspelen hoorde. Deze veranderen:

| Plugin | In de export |
|---|---|
| Sampler, audioclips, Slicex | 32-punts sinc-interpolatie in plaats van de instelling `Resamplingkwaliteit` (standaard 24 punten) |
| Sytrus (ook in Vocodex) | De render-oversampling van de patch en fijnere tabellen: de meeste patches draaien 8x overgesampled |
| 3x Osc | De HQ-render van FL Studio: anti-aliasing-oscillatoren renderen meerdere in fase verschoven kopieën |
| Fruity Granulizer | 32-punts sinc in plaats van 24 punten |
| Wave Traveller | Een sinc met 256 taps in plaats van een 6-puntscurve |
| Ogun | Kwaliteit 4, wat de patch ook zegt |
| Love Philter | Twee keer overgesampled, met fijnere stappen |
| Fast Dist, de distortion van Fruit Kick, Fruity WaveShaper | De interpolerende shapercurve; de HQ-schakelaar van WaveShaper gaat aan |

Met `HQ voor alle plugins` uit gebruikt de export bij al deze plugins de afspeelkwaliteit, zodat het bestand overeenkomt met wat je hoorde. Een realtime-export (via de hardware) speelt altijd in afspeelkwaliteit.

Sommige dingen veranderen bij elke export, wat `HQ voor alle plugins` ook zegt:

- Sawer, SimSynth, Drumaxx en PoiZone renderen in de eigen stappen van FL Studio, elk één tick van de PPQ van het project, zoals de render van FL Studio. Tijdens het spelen volgen ze de audiobuffer.
- LYNX Soundfont en het geluid van de video wachten tot hun bestanden helemaal geladen zijn, zodat er aan het begin niets ontbreekt.
- Samplers die bij het rekken hun toonhoogte houden, krijgen voor alle stemmen tegelijk een pitchshifter, zodat geen noot te laat begint.

## Dither

`Dither` voegt een heel kleine ruis toe voordat de samples worden afgerond op 16 of 24 bit. Het verandert de afrondingsfout, die de muziek kan volgen en bij zachte fades als een krassend gezoem kan klinken, in een gelijkmatige ruis ver onder de muziek.

| Keuze | Wat het doet |
|---|---|
| `Uit` | De samples worden alleen afgerond. Kies dit als het bestand naar een ander programma gaat dat met een hogere bitdiepte werkt |
| `TPDF` | Driehoekige ruis van ±1 stap van de laatste bit, de standaard-dither. De ruis is vlak over het hele spectrum |
| `TPDF + noise shaping` | Dezelfde ruis, waarbij de afrondingsfout naar de hoogste frequenties wordt geschoven, waar het oor het minst gevoelig is. Dit is de standaard |

Dither geldt alleen voor 16- en 24-bit WAV, FLAC en AIFF. 32-bit float-bestanden houden elke waarde exact, en de encoders van MP3, OGG en M4A ronden zelf af. De dither-ruis begint altijd hetzelfde, dus twee exports van hetzelfde nummer zijn identiek.

## Resamplingkwaliteit

Een sample dat op een andere toonhoogte of met een andere samplefrequentie dan zijn eigen speelt, moet tussen zijn opgeslagen waarden worden gelezen. `Instellingen › Audio › Resamplingkwaliteit` bepaalt hoe, net als de instelling van FL Studio: `2-punts lineair` en `6-punts Hermite` zijn het lichtst, de `sinc`-opties zijn schoner, en hoe meer punten, hoe minder aliasing bij hoge toonhoogtes maar hoe meer CPU. De standaard, 24-punts sinc, is die van FL Studio. Vanaf 64 punten stijgen de CPU-kosten tijdens het afspelen sterk.

De instelling geldt voor het afspelen. Met `HQ voor alle plugins` aan gebruikt een export 32-punts sinc, zoals de render van FL Studio. Staat het uit, dan gebruikt de export de instelling.

## Stems en tracks

![Het exportvenster ingesteld op FLAC met één bestand per mixer-insert, in totaal negen bestanden](/assets/img/wiki/export-flac-stems.webp)

`Bestanden` heeft drie stemmodi:

- `Eén per mixer-insert (stems)`: een bestand voor elke insert die geluid krijgt.
- `Eén per kanaal (stems)`: een bestand voor elk kanaal dat speelt.
- `Eén per kanaal, alleen instrumenten (geen sends of bussen)`.

Vink `Ook de volledige mix` aan om de mix naast de stems te krijgen. De regel onderaan toont hoeveel bestanden er geschreven worden.

Als het nummer secties in de sectiebaan heeft, knipt `Eén bestand per sectie` het bij de secties en noemt elk bestand naar zijn sectie. Bij stems krijgt elke sectie een eigen set. De knop ernaast (eerst `Alle`) opent de lijst met secties: haal het vinkje weg bij de secties die je niet als bestand wilt. De vinkjes worden met het project opgeslagen. Wil je de namen zelf kiezen, zet dan `$section` in de bestandsnaam: `$section` alleen geeft `Rain.wav` en `Door.wav`, en een tweede sectie met de naam Rain wordt `Rain 2.wav`. Met `Video (MP4)` aangevinkt krijgt elke sectie ook een eigen video. Een sectie zonder videoclip krijgt er geen, en de melding aan het eind noemt haar. Met `Staart` op `Rest laten staan` klinkt het geluid van een sectie na haar einde uit, en haar video loopt even lang door, tot in het beeld van de volgende sectie. Kies `Rest afknippen` voor een video die precies met haar sectie eindigt.

`Bestand › Exporteren › Alle Playlist-tracks` en `Alle Playlist-trackgroepen` schrijven één bestand per Playlist-track of per groep. In het menu van de Mixer opent `Opnemen naar schijf › Gearmde tracks renderen naar wave-bestand(en)...` (`Alt+R`) het exportvenster alleen voor de gearmde inserts.

## Veel bestanden in één keer omzetten

`Extra › Audiobestanden omzetten...` maakt van audiobestanden of hele mappen WAV, AIFF, FLAC, MP3, OGG of M4A, zonder project. M4A is er alleen op Windows en macOS.

1. Sleep bestanden of mappen naar het venster, of gebruik `Bestanden toevoegen...`.
2. Kies het formaat onder `Omzetten naar`, en of de nieuwe bestanden `Naast elk bronbestand` of `In één map` komen.
3. Klik op `Omzetten`.

De bronbestanden worden nooit gewijzigd, en geen bestaand bestand wordt vervangen: onder `Als naam bestaat` kies je tussen `Nummer toevoegen` en `Bestand overslaan`. `Tags, markers en loops behouden` neemt ze mee als het nieuwe formaat ze kan bevatten. `Niveau`, `Stilte aan de uiteinden` en `Fade-in en fade-out` veranderen niets tot je ze instelt.

Bij een bestand dat niet omgezet kan worden, staat de reden in de lijst. Klik in de Browser met rechts op een bestand of map en kies `Omzetten...`.

## Andere items van het menu Exporteren

| Opdracht | Toets | Wat het doet |
|---|---|---|
| `MIDI-bestand...` | `Ctrl+Shift+M` | Schrijft de noten als standaard MIDI-bestand (`.mid`) |
| `Masteren...` | `Ctrl+Alt+M` | Rendert het project en masterd het op een loudnessdoel in LUFS, op je eigen computer |
| `Gezipt looppakket...` | none | Het project en elke sample die het gebruikt in één `.zip`, als het gezipte looppakket van FL Studio |
| `Projectgegevensbestanden...` | none | Kopieert elk bestand dat het project gebruikt naar een map die je kiest; het project blijft zijn eigen bestanden gebruiken |
| `FL Studio-project...` | none | Een `.flp`, of een gezipt looppakket met elke sample |
| `Ableton Live-set (.als)...` | none | Een set voor Live 12 of Live 11 |
| `DAWproject (.dawproject)...` | none | Een project voor Bitwig Studio, Studio One, Cubase en andere apps die DAWproject lezen |
| `Voor andere apps...` | none | Eén map met stems, MIDI-bestanden, een Live-set, een FL Studio-project, de mixdown en een README, gezipt als je wilt |
| `Projectbotten...` | none | Kanaal- en effectpresets en scores, in een map |

## Exporteren naar FL Studio, Ableton Live en DAWproject

De `.flp` is een FL Studio 2026-project. Samplers, audioclips, de eigen generators en effecten van FL Studio, plugins van derden, patterns, de Playlist, de Mixer en automatisering gaan mee met hun instellingen. Voor dingen die FL Studio niet heeft, kies je tussen `Naar audio renderen (klinkt hetzelfde)` en `De dichtstbijzijnde FL-plugin gebruiken (blijft bewerkbaar, kan anders klinken)`. Bij de tweede keuze worden instrumenten die alleen in LYNX bestaan weggelaten. Modulators die de songpositie volgen worden automatiseringsclips: een gesynchroniseerde LFO wordt de clip-LFO van FL Studio, en steps, willekeurige bronnen en macro's worden punten. Followers, envelopes, keytrack en velocity worden weggelaten. Een rapport toont wat gerenderd, vervangen of weggelaten is. Details staan in [Overstappen van FL Studio](/wiki/coming-from-fl-studio/).

De `.als` bevat een MIDI-track per kanaal, audiotracks, groepen, returns, sends, racks en Drum Racks, VST2- en VST3-plugins met hun staat, markers, en automatisering van volume, pan en tempo. De eigen instrumenten en effecten van LYNX SHARE worden niet omgezet, maar hun tracks en noten blijven behouden. Helix is de uitzondering: dat wordt de Wavetable van Live. Automatisering van effectparameters en routes van insert naar insert vervallen. Details staan in [Overstappen van Ableton Live](/wiki/coming-from-ableton/).

De `.dawproject` bevat tracks, mappen, clips, noten, audio met zijn warpmarkers, automatisering, tempo, markers, de mixer met sends, en VST3-, VST2- en CLAP-plugins met hun staat. De eigen instrumenten en effecten van LYNX SHARE worden zo geschreven dat LYNX SHARE ze weer kan openen. Het clipraster, andere arrangementen en enkele details per noot worden weggelaten, en een rapport somt ze op.

`Bestand › Een kopie opslaan als FL Studio Mobile-project (.flm)...` schrijft een `.flm` voor FL Studio Mobile en kopieert de samples naar een map `<name> Samples` ernaast. Voor het opslaan somt een venster op wat de kopie verliest, zoals bij `Bestand › Een kopie opslaan voor een oudere LYNX...`. De `.flm` bewaart de noten en patterns (FL Studio Mobile heeft één pattern per track), het tempo, de tellen per maat, de toonsoort en de akkoordenset, de niveaus, panning, mute en solo van de mixer en de sends naar bussen, de eigen instrumenten van FL Studio Mobile (MiniSynth, SuperSaw, GMSynth en Transistor Bass, en de MiniSynth en Transistor Bass van FL Studio), drumsamplers als drumkit, Layers als een rack met meerdere instrumenten, elk Pocket-effect (FLM) met zijn mix en audioclips met niveau, panning, toonhoogte en omkering. Ze schrijft ook de DW Sampler (met zijn zones) en 3x Osc, en automatiseringsclips voor mixerniveau en panning, voor de Pocket-effecten (FLM) en voor de eigen waarden van DW Sampler en GMSynth. Andere instrumenten (voorlopig ook de Slicer en de SoundFont Player van FL Studio Mobile) houden hun noten op de MiniSynth van FL Studio Mobile, en effecten zonder FLM-module en automatisering van andere doelen, zoals de eigen knoppen van de synths en plugins van derden, vallen weg; alles staat in de lijst.

## Goed om te weten

- `Dither` is grijs bij MP3, OGG, M4A en 32-bit WAV, en de opties voor tempo en markers zijn grijs bij elk formaat behalve WAV.
- Bij `Playlist-selectie` zonder selectie in de Playlist wordt het hele nummer gerenderd. Het venster waarschuwt je.
- Als de Master-insert gemute is, waarschuwt het venster dat het bestand stil zal zijn.
- `Video (MP4)` onder `Ook opslaan` verschijnt alleen als het project een video heeft op een track die aan staat, en het heeft FFmpeg nodig. Het schrijft je videotracks zoals het videovenster ze toont, met de mix als geluid: de bovenste track eerst, zwart waar geen clip staat. Het geluid van de videobestanden zelf blijft weg, net als wanneer LYNX SHARE afspeelt. Wil je het gebruiken, klik dan met rechts op de clip en kies `Geluid naar een audioclip extraheren`. Met `Song (Playlist)` loopt de video door tot het einde van zijn laatste clip, in stilte zodra de muziek voorbij is. Bij één pattern, stems of een export in realtime wordt hij niet geschreven; het venster zegt dat naast het vinkje.
- `Realtime via de hardware renderen` verschijnt alleen als het project een actieve hardware-insert heeft. Die export duurt zo lang als het nummer.
- Overs: 16-bit- en 24-bit-bestanden en MP3, OGG en M4A knippen elke sample boven volle schaal (0 dBFS) af op volle schaal, wat hard kan klinken. Een 32-bit float WAV houdt de overs, zodat je hem later zonder schade zachter kunt maken. Zie [Headroom en overs](/wiki/mixer/#headroom-and-overs).
- Nultests: twee exports van hetzelfde project zijn sample voor sample identiek. Fruity Reeverb 2 telt in zijn tank een constante van 10⁻²⁰ (ongeveer −400 dB) op, zodat zijn uitsterven de CPU niet afremt (denormale getallen); in een stil deel kan een nultest tegen een andere render daarom zo'n klein restje tonen. Het ligt ver onder alles wat een bestand kan opslaan.
- Renderen naar audio, waarbij een insert naar een audioclip wordt gebounced, klinkt in deze versie ongeveer 5 dB luider dan de insert die het vervangt.
- Om een project naar een andere computer te verhuizen, kopieert `Bestand › Alles verzamelen en opslaan` de samples en opnames van buiten de projectmap erin (`Bestand › Altijd verzamelen en opslaan` doet dat bij elke keer opslaan), en zet `Bestand › Exporteren › Gezipt looppakket...` het project en elk bestand dat het gebruikt in één `.zip`.

## Gerelateerd

- [Bestandsformaten](/wiki/file-formats/)
- [Opdrachtregel](/wiki/command-line/)
- [Overstappen van FL Studio](/wiki/coming-from-fl-studio/)
- [Overstappen van Ableton Live](/wiki/coming-from-ableton/)
- [Mixer](/wiki/mixer/)
