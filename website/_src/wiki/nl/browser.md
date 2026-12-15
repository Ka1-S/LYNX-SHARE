---
source: 39fa82e8c1
---
![De Browser links met zijn drie tabs, het zoekvak, de mappenboom en de voorbeluisterstrook](/assets/img/wiki/browser-tree.webp)

De Browser toont je samplemappen, de inhoud van het huidige project en de plugins die LYNX SHARE kent. Druk op `Alt+F8` om hem te tonen of te verbergen. `F8` alleen opent de Plugin-kiezer, een aparte schermvullende weergave van elk instrument en effect.

## Een sample in het project laden

1. Druk op `Alt+F8` om de Browser te tonen.
2. Klik in de tab `ALLES` op een map om hem te openen.
3. Klik op een audiobestand om het te horen. Met `Up` en `Down` loop je door de bestanden en beluister je ze een voor een.
4. Sleep het bestand naar het [Channel Rack](/wiki/channel-rack/) voor een nieuw kanaal met de sample, of rechtsklik erop en kies `Openen in een nieuw kanaal`.
5. Of sleep het bestand naar de [Playlist](/wiki/playlist/) voor een audioclip.

## Tabs

| Tab | Toont |
|---|---|
| ALL | Het huidige project, de Plugindatabase en alle samplemappen |
| PROJECT | Alleen wat het huidige project gebruikt: patterns, effecten, generators, automatisering, audiobestanden |
| MET STER | De bestanden en mappen waaraan je een ster gaf (rechtsklik, dan `Met ster`) |

## Bladeren en voorbeluisteren

- Klik op een map om hem te openen of te sluiten. Rechtsklik erop voor een menu (alles inklappen, tonen in de bestandsbeheerder).
- Klik op een audiobestand om het te horen. De voorbeluisterstrook onder de lijst toont de golfvorm. Klik op de strook om het bestand opnieuw te horen, of sleep vanaf de strook alsof het het bestand zelf is.
- Het paneel boven de voorbeluisterstrook toont datum, grootte en pad van het geselecteerde bestand.
- Elk audiobestand dat LYNX SHARE kan laden staat in de lijst: WAV, AIFF, FLAC, OGG, Opus, WebM- / Matroska-audio, MP3, WavPack, M4A en AAC. Het filter `Audio` en het menu Bestandstypen gebruiken dezelfde lijst.

## Een sample gebruiken

| Actie | Wat het doet |
|---|---|
| Dubbelklikken | Speelt het bestand opnieuw voor, zoals in FL Studio. Met de LYNX-extra `Dubbelklik op een sample in de Browser om het aan een nieuw kanaal toe te voegen (LYNX)` voegt het een nieuw kanaal met de sample toe, en in de Clip-launch-indeling altijd |
| Rechtsklik › `Openen in een nieuw kanaal` | Nieuw kanaal met de sample |
| Naar het Channel Rack slepen | Nieuw kanaal, of laat het op een rij vallen om het daar te laden |
| Naar de Playlist slepen | Audioclip |
| `Enter` | Laadt het bestand in het geselecteerde kanaal |
| `Shift+Up` / `Shift+Down` | Gaat naar het vorige of volgende bestand en laadt het in het geselecteerde kanaal |

Met de laatste kun je verschillende samples ter plekke beluisteren terwijl het pattern speelt.

Het rechtsklikmenu van een sample heeft ook `Naar de Playlist sturen als audioclip`, `Openen in een nieuw Sampler-kanaal`, `Openen in een nieuw Fruity Granulizer-kanaal`, `Openen in een nieuw Fruity Slicer-kanaal`, `Openen in een nieuw Slicex-kanaal` en `Sample analyseren...` (hieronder).

## Andere bestandstypen

- **Project**: dubbelklikken opent het.
- **MIDI-bestand**: dubbelklikken opent het als project.
- **SoundFont of SFZ**: klikken speelt het voor, dubbelklikken maakt een LYNX Soundfont-kanaal (of laadt het in het geselecteerde kanaal). Bij een `.sf2` of `.sf3` opent rechtsklik › `Openen in DirectWave` de preset als nieuw DirectWave-kanaal en laadt `Naar de geselecteerde DirectWave sturen` hem in het geselecteerde DirectWave-kanaal.
- **DirectWave-, GigaStudio- of Kontakt-instrument** (`.dwp`, `.dwb`, `.gig`, onbeveiligde `.nki`): dubbelklikken, of rechtsklik › `Openen in een nieuw kanaal`, maakt er een DirectWave-kanaal mee, en `Naar het geselecteerde kanaal sturen` laadt het in het geselecteerde DirectWave-kanaal. Een `.gig` met meerdere instrumenten vraagt welk je wilt. Beveiligde Kontakt-bibliotheken worden geweigerd.
- **Mixerpreset**: dubbelklikken laadt het op de geselecteerde Mixer-inserts, of sleep het naar een insert.
- **Effectpreset**: sleep het naar een Mixer-insert.

## Plugindatabase

Het onderdeel Plugindatabase toont de ingebouwde instrumenten en effecten van LYNX SHARE en de geïnstalleerde plugins. Met `Shift+F8` spring je erheen.

- Dubbelklik op een instrument om het als nieuw kanaal toe te voegen, of sleep het naar het Channel Rack.
- Dubbelklik op een effect om het toe te voegen aan de geselecteerde [Mixer](/wiki/mixer/)-insert, of sleep het naar een insert of een effectslot.
- Rechtsklik op een plugin en kies `Hernoemen...` om hem te hernoemen. Daar is standaard geen toets voor: `F2` is in FL Studio de toets voor de vorige zoektreffer.
- Rechtsklik op een plugin en kies `Naar map verplaatsen` om plugins in mappen te sorteren. Het slotmenu van de Mixer en het toevoegmenu van het Channel Rack tonen dan elke hoofdmap.

## Een sample analyseren

![Het paneel Sample analyseren: tempo, toonsoort, lengte in maten en luidheid van een loop, met knoppen om ze in het project te gebruiken](/assets/img/wiki/analyse-sample.webp)

`Extra › Sample analyseren...` opent een paneel dat een audiobestand leest en je vertelt hoe je het in het project kunt gebruiken. Het opent ook via het rechtsklikmenu van een sample in de Browser, het menu van een audioclip in de Playlist, het menu van een kanaal in het Channel Rack en de knop `Analyseren` van een recente download. Sleep een bestand of een link op het paneel, of klik op `Bestand openen...`.

| Rij | Wat het toont |
|---|---|
| `Tempo` | Het tempo in BPM en hoe zeker de meting is, uit de tempogegevens van het bestand, de naam of de audio. ÷2 en ×2 corrigeren een meting op half of dubbel tempo |
| `Toonsoort` | De toonsoort met de Camelot-code en de parallelle toonsoort, plus de toonsoort en toonladder om in te stellen in NewTone of Auto-Tune |
| `Lengte` | De lengte in maten op het tempo van het project en op het eigen tempo van het bestand |
| `Loudness` | De geïntegreerde loudness (LUFS) en de true peak |

- `Gebruiken in project` zet het tempo en de toonsoort van het project op die van de sample (de aangevinkte; elk één stap voor ongedaan maken).
- `Aanpassen aan het projecttempo` warpt de clip naar het tempo van het project met zijn eigen toonhoogte (Auto-warp). Een bestand komt eerst in de Playlist.
- Sleep de golfvorm naar de Playlist of het Channel Rack, of gebruik `Naar Playlist sturen`, `Bewerken in de audio-editor...`, `Notities...` (Omzetten naar MIDI) en, voor een Playlist-clip, `Stems...`.

De analyse draait op de achtergrond en wordt per bestand onthouden, dus als je het opnieuw opent zie je de waarden meteen.

## Recente downloads

Het onderdeel `Recente downloads`, na de Plugindatabase, toont de audiobestanden die in de laatste 30 dagen in je map Downloads zijn aangekomen, de nieuwste eerst, en de bestanden die door `Audio ophalen via een link...` zijn opgeslagen. Onvoltooide downloads blijven weg. Wijs naar een bestand en klik op `Analyseren` om het in het analysepaneel te openen.

De map wordt pas bewaakt nadat je het onderdeel voor het eerst opent, met de wijzigingsmeldingen van het systeem. Als er een nieuw audiobestand binnenkomt, biedt een melding aan het te analyseren. Klik met rechts op het onderdeel voor `De map Downloads openen`, `De map Downloaded van LYNX openen`, `Audio ophalen via een link...` en `Hide Recent downloads (Settings › LYNX extras)`. De schakelaar is `Recente downloads in de Browser (LYNX)` bij de LYNX-extra's, standaard aan.

## Audio ophalen via een link

`Extra › Audio ophalen via een link...`, het veld `Ophalen via een link` van het analysepaneel, of een link die op het paneel wordt gesleept, slaat een bestand van het web op in `Documents/LYNX/Downloaded`, toont het onder Recente downloads en analyseert het.

- Het accepteert directe links naar audiobestanden (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` en de andere audiotypen) en Internet Archive-items, waarbij het eerste originele audiobestand van het item wordt gekozen.
- Al het andere wordt geweigerd: download het in plaats daarvan met je browser, en LYNX SHARE toont het onder Recente downloads.
- Een bestand dat geen audio blijkt te zijn, wordt verwijderd. In de offlinemodus wordt niets opgehaald, en er wordt niets overschreven.

Haal alleen audio op en gebruik alleen audio waarvoor je de rechten hebt: jij bent daarvoor verantwoordelijk, en ook voor het naleven van de voorwaarden van de site.

## De tab PROJECT

Patterns in deze lijst kun je aanklikken om ze het huidige pattern te maken, dubbelklikken om ze in de [Piano Roll](/wiki/piano-roll/) te openen, of naar de Playlist slepen. Het onderdeel van het huidige project toont ook de bewerkgeschiedenis: klik op een stap om ernaar terug te gaan.

## Zoeken

Druk op `Ctrl+F` om de cursor in het zoekvak te zetten. Het zoekt in de geselecteerde map (of in alle mappen) en daaronder. In de tab PROJECT zoekt het in de onderdelen van het project.

Alle woorden moeten overeenkomen. Het vak begrijpt ook `OR`, een minteken om een woord uit te sluiten, en jokertekens met `*`:

```
kick -loop
snare OR clap
hat*.wav
```

De mappen worden op de achtergrond geïndexeerd. Met `Zoekindex vernieuwen` in het menu van de Browser bouw je de index opnieuw op.

## Je eigen mappen

Gebruik `Map toevoegen` in de maplijst van de Browser om een map met samples, projecten of SoundFonts toe te voegen. Onder `Opties › Bestandsinstellingen (zoekmappen)` staan de zoekmappen.

## Toetsen

De pijltoetsen, `Enter`, `F2` en `F3` werken alleen als de Browser de focus heeft.

| Commando | Toets | Wat het doet |
|---|---|---|
| Browser tonen | `Alt+F8` | Toont of verbergt de Browser |
| Plugin-kiezer | `F8` | Opent de schermvullende Plugin-kiezer |
| Plugindatabase | `Shift+F8` | Springt naar het onderdeel Plugindatabase |
| Zoeken | `Ctrl+F` | Zet de cursor in het zoekvak |
| Doorlopen en voorbeluisteren | `Up` / `Down` | Selecteert het vorige of volgende bestand en speelt het af |
| Map sluiten | `Left` | Sluit een map of gaat naar de bovenliggende map |
| Map openen | `Right` | Opent een map |
| Laden | `Enter` | Laadt het bestand in het geselecteerde kanaal |
| Doorlopen en laden | `Shift+Up` / `Shift+Down` | Gaat naar het vorige of volgende bestand en laadt het in het geselecteerde kanaal |
| Vorige zoektreffer | `F2` / `Shift+F3` | Selecteert het vorige item dat bij de zoekopdracht past |
| Volgende zoektreffer | `F3` | Selecteert het volgende item dat bij de zoekopdracht past |
| Structuur inklappen | `Ctrl+Up` | Sluit alle mappen |

## Goed om te weten

- Een map uit de lijst halen verwijdert hem niet van de schijf.
- `F8` en `Alt+F8` zijn verschillende dingen. `F8` is de Plugin-kiezer, `Alt+F8` is de Browser.
- Zoekresultaten komen uit een index die op de achtergrond wordt opgebouwd. Met `Zoekindex vernieuwen` in het menu van de Browser bouw je hem opnieuw op.
- `Enter` laadt het bestand in het geselecteerde kanaal. Dubbelklikken op een sample speelt het alleen voor, tenzij de LYNX-extra `Dubbelklik op een sample in de Browser om het aan een nieuw kanaal toe te voegen (LYNX)` aan staat (de Clip-launch-indeling voegt het altijd toe).

## Gerelateerd

- [Channel Rack](/wiki/channel-rack/)
- [Plugins van derden](/wiki/plugins/)
- [Bestandsformaten](/wiki/file-formats/)
- [Bewerkgeschiedenis](/wiki/undo-history/)
- [Instrumenten en effecten](/instruments-and-effects/)
