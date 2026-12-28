---
source: d48e28015d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![De pagina General van het venster Settings, met de paginatabs bovenaan](/assets/img/wiki/settings-general.webp)

Het venster Instellingen heeft negen pagina's: MIDI, Audio, Algemeen, Bestanden, Thema, Project en Info in de volgorde van FL Studio, daarna de eigen pagina's Ableton Link en LYNX extras. Een versie met de Downloader heeft ook de pagina Downloader. Project en Info horen bij het geopende project en worden ermee opgeslagen; de andere pagina's horen bij het programma. Elke pagina heeft een eigen item bovenaan het menu `Opties`.

## Een instelling wijzigen

1. Open het menu `Opties` en kies een pagina, bijvoorbeeld `Algemene instellingen...`.
2. Klik bovenaan op een andere tab om naar een andere pagina te gaan.
3. Wijzig de instelling. Ze werkt direct, behalve de taal en het interfacelettertype, die werken zodra LYNX SHARE opnieuw start.
4. Om een pagina opnieuw te beginnen klik je onderaan het venster op `Deze pagina resetten` en bevestig je. Met `Ongedaan maken` haal je het enkele seconden terug. Wat de setup de jouwe maakt blijft: de taal en de lay-outstijl, de audio- en MIDI-apparaten, de controllerkoppelingen en je opgeslagen themapresets. De pagina's Project, Info en Bestanden hebben geen reset.

`F10` opent de MIDI-pagina en `F11` de pagina Info.

## Audio

`Opties › Audio-instellingen...`. Driver, apparaten, samplefrequentie, buffergrootte en opname. [Audio instellen](/wiki/audio-setup/) beschrijft deze pagina. Onder `Opname` biedt `Bestandsformaat` nu ook `WAV 16 bit (de samplefrequentie van het apparaat)`.

## MIDI

![De MIDI-pagina: ingangsapparaten, uitgangsapparaten met master sync, en externe sync](/assets/img/wiki/settings-midi.webp)

`Opties › MIDI-instellingen...`

| Instelling | Wat het doet |
|---|---|
| Invoerapparaten | Elk apparaat kan worden uitgezet, naar één MIDI-kanaal luisteren, en een vast kanaal van het Channel Rack bespelen in plaats van de geselecteerde |
| `Type controller` | Per ingangsapparaat: `Automatisch detecteren`, `Generieke controller` of een controllerprofiel, zoals Mackie Control. De regel ernaast noemt de poort die de lampjes en het display krijgt |
| `MPE-controller` | Aan het eind van de MIDI-kanaallijst van een apparaat. Elke noot komt met zijn eigen bend, timbre en druk. Een tweede vak stelt de ledenkanalen in |
| `Lijst vernieuwen` | Zoekt opnieuw naar apparaten en leest je controllerprofielen opnieuw in |
| `Map met controllerprofielen` | Opent de map voor je eigen controllerprofielen (`*.lynxctl`) |
| `Master-sync versturen` | Stuurt MIDI clock met Song Position Pointer, of MIDI Time Code, naar een uitgangsapparaat. `Offset (ms)` stuurt hem later of eerder |
| `All notes off versturen` | Stuurt all notes off naar het apparaat bij init en na een export |
| `Sync met externe clock` | LYNX SHARE volgt de MIDI-clock van de gekozen ingang: tempo, start, continue, stop en positie |
| `Velocity` | Voor noten van MIDI-apparaten: zoals gespeeld, zacht, hard of vast |
| `Kanaal van de performance-modus` | Noten op dit kanaal lanceren Playlist-clips in Performance-modus |
| `Songmarker-sprong` | Noten op dit kanaal verplaatsen het nummer naar een marker in plaats van te spelen |
| `Pickup (takeover-modus)` | Een controller beweegt een parameter pas nadat hij de huidige waarde heeft bereikt |
| `Voetpedaal bepaalt het einde van noten` | Standaard aan: het sustain- en het sostenutopedaal houden noten vast. Uit gaat het pedaal naar de plugins |
| `Een gamecontroller gebruiken` | Een gamecontroller bedient het transport en kan net als een MIDI-controller worden gekoppeld. Standaard uit |
| Koppelingen | De controllerkoppelingen van dit project, daarna de globale, met `Ontkoppelen` en `Alles verwijderen` |

## Algemeen

`Opties › Algemene instellingen...`

| Instelling | Wat het doet |
|---|---|
| `Lay-outstijl` | Pattern-lay-out (standaard), Clipstart-lay-out of Eenvoudige lay-out |
| `Standaardsjabloon`, `Project bij het starten` | De template die opent met `Bestand › Nieuw`, en wat opent bij het opstarten: `Leeg project`, `Standaardsjabloon` of `Laatst gebruikt project`. Met `Bestand › Opslaan als sjabloon...` voeg je je eigen toe |
| `Sessieclips uit Live-sets` | Waar de sessieclips van een geïmporteerde Live-set heen gaan: het clipraster, of de Playlist na het arrangement |
| `Taal`, `Lettertype van de interface` | Toegepast bij de volgende start. De lijst met lettertypen toont elk lettertype in zijn eigen letterbeeld |
| `Interfacegrootte`, `Menuruimte` | Schaal van de hele interface, en compacte of ruime menu's |
| `Golfvormen` | Schoon (de kleur van de clip) of spectrale kleuren, eventueel met gescheiden stereokanalen |
| `Nootnamen`, `Zwarte toetsen` | Engelse, Germaanse of solfège-namen, met kruisen of mollen |
| `Pluginstijl` | Het uiterlijk van de ingebouwde pluginvensters: automatisch, of één stijl voor elke plugin |
| `Animaties`, `Animatiesnelheid` | Interface-animaties, en hoe vaak de afspeelkop en de meters bewegen |
| `Tragere animatie terwijl LYNX SHARE op de achtergrond staat` | Windows en macOS: zolang een ander programma de focus heeft, bewegen de afspeelkop en de meters hoogstens 30 keer per seconde (standaard aan; bespaart CPU) |
| `Tekenen met de GPU (Direct2D)` | Zet uit als het grafische stuurprogramma crasht of het scherm flikkert |
| Opstarten | Splashscreen, opstartgeluid, en bij elke start op de achtergrond zoeken naar nieuwe plugins |
| Bewerken | Typtoetsenbord als piano, kanaaleditors open houden, de seektijd onthouden, uitgerekte patternclips loopen |
| `Alle nieuwe plug-ins losmaken` | Aan: het venster van een plugin die je toevoegt opent losgemaakt, bovenop de panelen. Uit (standaard): het opent vastgemaakt in het hoofdvenster |
| `Monofoon schilderen in de Piano Roll` | Aan: het Paint-gereedschap vervangt de noten onder elke nieuwe noot, en Shift tekent erboven. Uit: andersom |
| `Gekoppelde modules automatisch selecteren` | Een pluginvenster focussen selecteert zijn mixertrack. Standaard aan |
| `Voorrang van het typtoetsenbord standaard uitschakelen` | Voor plugins die je vanaf dat moment toevoegt. Standaard uit |
| `Maximaal aantal ongedaan-maakstappen` | 25 tot 1000 |
| `Berichten beheren` | Onder `Tips en waarschuwingen`. Aangevinkte meldingen worden getoond. Vink er een uit om zijn vraag over te slaan |
| Back-up | Hoe vaak een back-upkopie wordt opgeslagen, hoeveel er per project bewaard blijven, en `Back-upmap openen`. `Om naam en locatie vragen bij het opslaan van een nieuw project (FL's Opslaan als-venster)` zet het venster Save as weer aan na `Dit niet meer tonen` |
| `Plugins in een apart proces draaien` | Een crashende plugin haalt LYNX SHARE niet onderuit. Standaard uit |
| `Ontbrekende plugins vervangen door LYNX-SHARE-equivalenten` | Standaard aan. Als een project een plugin van derden gebruikt die niet is geïnstalleerd, laadt de vervanger van LYNX SHARE met overeenkomstige instellingen waar hij die heeft. Het project behoudt de originele plugin en gebruikt hem weer zodra hij is geïnstalleerd |
| `Aantal open plug-in-editors beperken` | Maximaal 25 pluginvensters blijven open. Standaard aan |
| `Crashrapporten` | Vragen na een crash of freeze (standaard), altijd versturen of nooit versturen |
| `Automatisch controleren op updates` | De updatecontrole bij het opstarten, met `Nu controleren`. Is de laatste automatische controle mislukt, dan zegt een regel eronder wanneer en waarom |
| `Offlinemodus (helemaal geen netwerkverbinding)` | Geen updatecontrole, geen upload van crashrapporten, geen modeldownload en geen livesessie, vanaf het moment dat je het aanzet en bij elke start. De venstertitel toont `(offline)`, en weblinks worden gekopieerd in plaats van de browser te openen. `LYNX_OFFLINE=1` of `--offline` zet het voor één keer aan |

## Thema

`Opties › Thema (kleuren, achtergrond)...`

| Instelling | Wat het doet |
|---|---|
| Themavak | Kiest een preset. `Importeren...` en `Exporteren...` lezen en schrijven `.lynxtheme`-bestanden, `Preset opslaan...` bewaart het huidige thema, `Standaardthema` zet het standaardthema terug |
| `Accentkleur`, `Achtergrond`, `Werkruimte` | De drie kleuren van een thema. De kleur van de werkruimte kan automatisch de achtergrond volgen |
| Werkruimteafbeelding | Een PNG, JPEG of GIF achter de vensters, met `Afbeeldingsschaal`, `Dekking afbeelding` en `Afbeelding donkerder` |
| Opstartgeluid | Je eigen geluid van 30 seconden of korter, of dat van LYNX SHARE zelf (`Standaardgeluid`) |

## Bestanden

`Opties › Bestandsinstellingen (zoekmappen)...`

| Instelling | Wat het doet |
|---|---|
| Zoekmappen voor ontbrekende samples | Het venster Ontbrekende bestanden zoekt zelf in deze mappen en hun submappen |
| Browsermappen | Getoond in de maplijst van de Browser, en ook doorzocht op ontbrekende samples |
| Pluginmappen | Gescand op plugins door `Opties › Plugins scannen` |

## LYNX extras

`Opties › LYNX-extra's...`. De eigen toevoegingen van LYNX SHARE op één plek. Enkele die alleen het uiterlijk veranderen staan standaard aan, net als een paar kleine toevoegingen: MIDI-bestanden die op de Playlist worden neergezet worden patternclips, de gain-greep van een clip blijft in beeld, nieuwe Clip-launch-projecten krijgen een mixertrack voor elke track, de lijst Recent en één rij per plugin in de pluginlijsten, de MIDI-voorbeluistering, het aanvullen met Tab en Recente downloads in de Browser, en in de Clip-launch-lay-out volgt neergezette audio het tempo. Twee die aan staan veranderen het geluid: uitgerekte patternclips herhalen hun pattern, en in de Simple-lay-out neemt een neergezette loop het tempo en de toonsoort uit zijn audio over. De rest staat uit. **FL-exact** zet elke extra uit, behalve twee die FL Studio ook heeft: Esc sluit het venster met focus, en het startscherm. **Recommended** zet elk terug op zijn standaard. Elke schakelaar is dezelfde instelling als in het menu of op de pagina die zijn regel noemt, en de regel van elke schakelaar die standaard aan staat zegt dat.

| Instelling | Wat het doet |
|---|---|
| `Luidheidsmeter naast de Master (LYNX)` | Loudness op korte termijn en geïntegreerd (LUFS) en de true peak van de Master, met een Reset-knop |
| `Alleen gebruikte inserts tonen` | Verbergt de Mixer-inserts die niets gebruikt |
| `Koppelingen naar verwijderde inserts grijs bewaren (LYNX)` | Een insert verwijderen laat de koppelingen die erin gingen staan, zodat ze opnieuw kunnen worden verbonden |
| `Mixergroepen volgen de Playlist (LYNX)` | De groepen van de Mixer weerspiegelen de trackgroepen van de Playlist |
| `Automatiseringsbanen` | Automatisering kan in banen onder een Playlist-track staan |
| `Liniaal: songmaten (LYNX)` | De liniaal van de Piano Roll toont de maatnummers van de plek in de song waar het pattern speelt |
| `De waarde van een regelaar naast de muis tonen bij aanwijzen (LYNX)` | De waarde verschijnt naast de cursor, niet alleen in de hintbalk |
| `Na loopopname speelt alleen de laatste doorgang` | De eerdere doorgangen blijven eronder, gemute |
| `W toont of verbergt het venster van het geselecteerde apparaat` | Een toets voor de Device-weergave |
| `Een apparaat selecteren selecteert de insert ervan in de Mixer` | De Mixer volgt het apparaat dat je in de Device-weergave kiest |
| `Een gamecontroller gebruiken` | Dezelfde schakelaar als op de MIDI-pagina |
| `Een trackkop slepen verplaatst de track (LYNX)` | Aan. Gewoon slepen aan de kop van een Playlist-track verplaatst de track. Uit: alleen `Alt`+slepen doet dat, zoals in FL Studio |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | Aan. Audio- of MIDI-bestanden die je in je bestandsbeheerder hebt gekopieerd, worden geplakt zoals een drop ze zou plaatsen: in de Playlist, het Channel Rack of de Browser |
| `Een effectslot naar een andere insert slepen om het te kopiëren (LYNX)` | Aan. De naam van een slot, uit het effectenpaneel naar een strip gesleept, kopieert het effect met zijn instellingen |
| `Opslaan als en Opslaan in nieuwe projectmap gebruiken het Opslaan als-venster (LYNX)` | Uit. Opslaan als van een al opgeslagen project gebruikt het venster Save as in plaats van het bestandsvenster |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | Aan. Met meerdere kanalen geselecteerd in het Channel Rack beweegt de knop op elk van hen |
| `Knoppen en muteschakelaars van een geselecteerd kanaal veranderen alle geselecteerde kanalen (LYNX)` | Uit. Hetzelfde zonder `Shift`, ook voor een reset en de muteschakelaar, zoals in de mixer van Ableton Live |
| `Recente downloads in de Browser (LYNX)` | Aan. De Browser toont de audiobestanden die in je map Downloads aankomen, elk met een knop `Analyseren`, en een melding biedt aan een nieuw bestand te analyseren. Zie [Browser](/wiki/browser/#recent-downloads) |
| `Audio die in de Clip-launch-indeling wordt gesleept volgt het tempo` | Aan. Audio die in de Clip-launch-lay-out wordt neergezet, wordt gewarpt naar het tempo van het project (Auto-warp), in dezelfde stap voor ongedaan maken als het neerzetten |
| `Audio die op de Playlist wordt gesleept volgt het tempo (Pattern-indeling, LYNX)` | Uit. Hetzelfde in de Pattern-lay-out, waar FL Studio een neergezette clip laat zoals hij is |

## Project

![De pagina Project: tijdinstellingen, groove en stemming, timebase en Playlist-opties](/assets/img/wiki/settings-project.webp)

`Opties › Projectinstellingen (tempo, maatsoort)...`

| Instelling | Wat het doet |
|---|---|
| `Tijdinstellingen` | Tijdsindeling (tellen per maat, steps per tel) of een traditionele maatsoort (teller en noemer) |
| `Tempo`, `Tellen per maat` | Het tempo van het project en het aantal tellen in een maat |
| `Swing`, `Master-pitch` | De globale swing en de master-pitch in cents |
| `Automatische crossfades` | Overlappende audioclips op een track faden over de overlap in elkaar |
| `Standaard fade`, `Standaard crossfade` | Onder `Clip-fades en crossfades`: de lengte en vorm van de fades die LYNX SHARE toevoegt (5 ms, S-curve of recht) en van zijn crossfades (10 ms, S-curve of gelijk vermogen). Dit zijn jouw instellingen, niet die van het project |
| `Geïmporteerde en neergezette audioclips krijgen een fade-in en fade-out (LYNX)`, `Opgenomen audioclips krijgen een fade-in en fade-out (LYNX)`, `Een knip geeft beide stukken een fade op de knip (LYNX)` | Standaard uit, omdat FL Studio geen van alle heeft. Ze staan ook in LYNX extras |
| `Crossfade op een knip` | Geen crossfade, of een links van de snede, rechts ervan of erop gecentreerd |
| `Die van FL (geen fades)` | Zet elke schakelaar uit en zet de lengtes en vormen terug |
| `Comp-crossfade` | De crossfadelengte bij het comppen van takes, in milliseconden |
| `Afgekapte noten in clips spelen` | Een noot die voor een patternclip begint, speelt vanaf het begin van de clip |
| `Snelle declick voor afkapgroepen` | Snellere ramping als afkapgroepen noten afkappen |
| `Panwet` | Circular (midden op 0 dB, +3 dB aan de kant waarheen gepand wordt) of Triangular (de luidere kant behoudt zijn niveau). Voor Mixer-inserts en Sampler-kanalen |

## Aanpassen

Het venster `Aanpassen` is geen pagina van de Instellingen. Klik met rechts op de werkbalk en kies `Werkbalk aanpassen...`, of klik met rechts op de kop van een Playlist-track en kies `Onderdelen van de trackkop...`.

| Tabblad | Wat het doet |
|---|---|
| `Werkbalk` | Welke werkbalkpanelen worden getoond, hun volgorde en breedte, en je eigen werkbalkpresets |
| `Vastgezette acties` | De opdrachten die je vanuit het opdrachtenpalet aan de werkbalk hebt vastgemaakt |
| `Trackkop` | De bedieningselementen die de gekoppelde trackkoppen van de Playlist tonen, en volume als fader of als knop |
| `Menu's` | Kies een hoofdmenu of een rechtsklikmenu en verberg, verplaats of kleur dan de items en voeg scheidingslijnen toe. `Dit menu resetten` en `Alle menu's resetten` zetten alles terug. Een verborgen item werkt nog steeds vanuit het opdrachtenpalet en met zijn sneltoets |

## Info

`Opties › Projectinfo...`. Titel, auteur, genre, weblink en opmerkingen van het project, en `Deze pagina tonen wanneer het project wordt geopend`. Onderaan staat wanneer het project is gemaakt en de werktijd.

## Waar LYNX caches bewaart

LYNX SHARE bewaart wat werk op schijf, zodat het volgende afspelen of openen sneller gaat. Deze bestanden mag je altijd verwijderen. Ze worden opnieuw gemaakt wanneer dat nodig is, en geen enkel project hangt ervan af, behalve in één geval hieronder.

| Wat | Waar | Grootte |
|---|---|---|
| Uitgerekte kopieën van samples (gemaakt als je tempo of toonhoogte wijzigt) | Een map met de naam `LYNX-cache` in de tijdelijke map van het systeem | Teruggebracht tot 3/4 van 1 GB als ze boven 1 GB komt, oudste eerst |
| Gedecodeerde kopieën van samples die geen WAV zijn, voor snel afspelen | Dezelfde map `LYNX-cache` | Teruggebracht tot 3/4 van 2 GB als ze boven 2 GB komt, oudste eerst |
| Afbeeldingen van golfvormen (`wavecache`) | Cachemap van LYNX SHARE (hieronder) | Hoogstens 600 bestanden; de oudste gaan eerst |
| Pluginafbeeldingen voor de pluginlijst (`plugin-thumbs`) | Cachemap van LYNX SHARE | Klein |
| Geluid uit een video, M4A / AAC gedecodeerd naar WAV, en ADR-pieptonen (`video-audio`, `adr`) | Cachemap van LYNX SHARE | Geen limiet |

De cachemap van LYNX SHARE is `~/.cache/LYNX` op Linux (of onder `$XDG_CACHE_HOME`), `~/Library/Caches/LYNX` op macOS, en de instellingenmap `LYNX` op Windows (`%APPDATA%\LYNX`).

Het opschonen draait één keer per sessie, op de achtergrond. Achtergebleven tijdelijke bestanden in de stretch-cache die ouder zijn dan een uur worden ook verwijderd.

Pas op in één geval: als je het geluid van een video naar de Playlist stuurt, wijst het project naar de uitgepakte WAV in `video-audio`. Maak die map niet leeg zolang een project hem gebruikt. `Bestand › Alles verzamelen en opslaan` kopieert zulke bestanden in het project.

## Een project opruimen

Deze opdrachten verwijderen bestanden van een project, en ze vragen eerst om bevestiging:

| Opdracht | Wat het doet |
|---|---|
| `Bestand › Ongebruikte opnames verwijderen en opslaan...` | Verwijdert de takes van dit project in de map `Audio/Recorded` die geen kanaal of clip gebruikt, en slaat daarna op. Ze gaan naar de prullenbak als het systeem er een heeft. Sla het project eerst op. Als je een project sluit dat takes heeft die het niet gebruikt, vraagt LYNX SHARE hetzelfde |
| `Extra › Macro's › Ongebruikte audioclips opruimen` | Verwijdert de audioclips die op geen enkele Playlist-track staan |
| `Bestand › Alles verzamelen en opslaan` | Kopieert de bestanden van buiten de map van het project erin, en slaat op |

Back-ups en automatische opslagen staan in de map `autosave` van de instellingenmap. LYNX SHARE roteert ze zelf.

Als een opslagactie wordt onderbroken, kan naast het project een verborgen bestand met een naam als `.<project>_temp<letters>.lynx` achterblijven. Het is een gedeeltelijke kopie. Als het project zelf gewoon opent, kun je het verwijderen.

## Goed om te weten

- De timebase staat vast op 960 ticks per kwartnoot. Projecten uit FL Studio worden daarnaar omgezet.
- Wijzigingen van de maatsoort langs het nummer staan niet op de pagina Project. Voeg een maatsoortmarker toe op de liniaal van de Playlist.
- `Plugins in een apart proces draaien` geldt voor plugins die vanaf dat moment worden geopend. Open het project opnieuw om de andere te verplaatsen.
- De update-instellingen ontbreken in de Microsoft Store-versie, omdat de Store hem bijwerkt.
- Sneltoetsen staan in `Opties › Sneltoetsen beheren...`, niet op een pagina van Instellingen.
- Sommige schakelaars staan in menu's, niet in dit venster. `Lage latentie tijdens opnemen` staat in het menu met opnameopties naast de opnameknop en in het menu `Opnemen naar schijf` van de Mixer. `Klavierstijl` staat in het menu View van de Piano Roll.
- De plugindatabase is een map, `Plugindatabase` in de map `LYNX` van je documenten. Je kunt hem indelen in de bestandsbeheerder.

## Gerelateerd

- [Audio instellen](/wiki/audio-setup/)
- [MIDI-controllers](/wiki/midi-controllers/)
- [Sneltoetsen](/wiki/shortcuts/)
- [Plugins](/wiki/plugins/)
- [Lay-outs](/wiki/layouts/)
