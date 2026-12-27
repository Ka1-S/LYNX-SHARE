---
source: a78af7eb3d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![De Playlist met clips op tracks](/assets/img/playlist.webp)

In de Playlist worden patterns een song. Op de tracks staan drie soorten clips: patternclips, audioclips en automatiseringsclips. Druk op `F5` om hem te tonen of te verbergen, en op `Enter` om hem te maximaliseren of te herstellen.

Het transport heeft twee modi. De Pattern-modus speelt het huidige pattern in een lus. De Song-modus speelt de Playlist. Druk op `L` om te wisselen.

## Een pattern in de song plaatsen

1. Druk op `F5` om de Playlist te tonen.
2. Klik in het Picker-paneel op een pattern. De Picker toont de patterns, audio en automatisering van het project, en wat je aanklikt wordt de clipbron.
3. Druk op `P` voor het Potlood.
4. Klik op een track om de clip te plaatsen. Houd de knop ingedrukt en sleep om hem te positioneren.
5. Druk op `B` voor de Kwast en sleep langs een track om clips aan elkaar te schilderen.
6. Druk op `L` voor de Song-modus en dan op `Space` om af te spelen.

Audiobestanden kun je vanuit de [Browser](/wiki/browser/) naar de Playlist slepen. `Ctrl+V` plakt ook audio- of MIDI-bestanden die je in Verkenner, Finder of een Linux-bestandsbeheerder hebt gekopieerd, op de afspeelpositie op de geselecteerde track (`Ctrl+V pastes files copied in the file manager (LYNX)`, standaard aan). Ook `Bestand › Importeren › Audiobestand...` zet bestanden daar neer.

## Tools

![De werkbalk van de Playlist met het arrangementvak, de tools en het snapvak](/assets/img/wiki/playlist-tools.webp)

De letters werken zolang de pianofunctie van het typetoetsenbord (`Ctrl+T`) uit staat.

| Tool | Toets | Wat het doet |
|---|---|---|
| Potlood | `P` | Klikken plaatst de clip van de Picker |
| Kwast | `B` | Slepen schildert clips aan elkaar |
| Gum | `D` | Klikken of slepen verwijdert |
| Mute | `T` | Klikken of slepen mute of unmute clips |
| Mes | `C` | Sleep een lijn om dwars door clips te knippen, klikken knipt op dat punt |
| Lasso | `E` | Slepen trekt een selectiekader. `Shift` voegt toe, of haalt weg als de eerste clip die hij raakt geselecteerd is |
| Zoom | `Z` | Klikken zoomt in, een bereik slepen zoomt daarheen, rechtsklikken zoomt uit |
| Luisteren | `Y` | Klikken of slepen speelt af vanaf dat punt |
| Slip | `S` | Slepen verschuift de inhoud van de clip binnen de clip |

## Werken met clips

- Sleep een clip om hem te verplaatsen. `Shift`+slepen maakt een kopie.
- Sleep het einde van een clip om hem aan te passen. Het begin slepen trimt hem terwijl de inhoud op zijn plaats blijft.
- Rechtsklikken verwijdert een clip. `Ctrl`+slepen selecteert. In de Pattern-lay-out selecteert `Ctrl`+klikken alleen die clip en voegt `Ctrl+Shift`+klikken hem toe aan de selectie of haalt hem eruit, zoals in FL Studio 2026. De Clipstart- en de Eenvoudige lay-out houden daarvoor `Ctrl`+klikken.
- Dubbelklik op een clip om hem te openen.
- De knop linksboven op een clip opent het clipmenu (uniek maken, hernoemen en kleuren, chop, en voor audio: pitch, aanpassen aan tempo, reverse).
- Het menu van een audioclip volgt de indeling van FL Studio in twee kolommen. De linkerkolom heeft de sectie `Audioclip` (`Voorbeluisteren`, `Gemute`, `Hernoemen en kleuren...`, `Kleur wijzigen...`, `Willekeurige kleur`, `Pictogram wijzigen...`, `Bronkanaal selecteren`, `Kanaalinstellingen`, `Uniek maken`, `Alle vergelijkbare clips selecteren`, `Delete`, `Eigenschappen...`) en de sectie `Regio` (`Regio selecteren`, `Chop`). De rechterkolom heeft `Sample` (`Uniek maken als sample`, `Sample bewerken`, `Stems uit sample halen`, `Tempo detecteren`, `Aanpassen aan tempo`), `Automatisering` (`Automatiseren › Panning` of `Volume`, `Crossfade met`) en `Fades` (`Fades herstellen`). De eigen items van LYNX SHARE, zoals `Hier splitsen`, `Reverse`, `Normaliseren` en `Omzetten naar MIDI`, komen als laatste, onder een streep.
- `Automatiseren › Panning` of `Volume` maakt een automatiseringsclip zo lang als de audioclip, op zijn track, voor de pan of het volume van de Levels adjustment van het kanaal.
- Houd `Alt` ingedrukt tijdens het slepen om de snap te negeren.
- Audioclips hebben fade-handvatten en een clipgain die je omhoog of omlaag sleept. Klik met rechts op een fade-handvat voor het menu, met `Crossfade maken`. Klik met rechts op het gain-handvat voor `Gain resetten` en `Normaliseren`.
- `Shift+M` schakelt Stretch: de grootte van een audioclip wijzigen rekt dan de audio in plaats van hem af te knippen.
- Om een punt van de audio op zijn plaats te houden terwijl je rekt, klik je met rechts op de STRETCH-knop en zet je `Rekken vanaf de songpositie (LYNX)` aan. Zet de songpositie in de clip: een speld toont hem op de strook onder de titel van de clip. Sleep een tel op die strook naar de rasterlijn die je wilt, aan een van beide kanten van de speld, of draai het wiel erboven.
- Ingezoomd tot een audioclip zijn samples toont, wordt de lijn door het midden zachter, zodat de golf op zichzelf leesbaar is. `Playlist › Beeld › Middellijn over audioclips` heeft ook de lijn van FL Studio en helemaal geen lijn.
- `Shift+Left` en `Shift+Right` verplaatsen de geselecteerde clips één snapstap, `Shift+Up` en `Shift+Down` één track. `Alt+Left` en `Alt+Right` verplaatsen ze één schermpixel bij de huidige zoom, zonder snap. Zonder geselecteerde clip verschuiven alle clips.
- `Uniek maken als sample` in het menu van een audioclip geeft de clip een nieuw bestand met wat hij speelde, met pitch, stretch en reverse al in de audio verwerkt.
- Een audioclip met warpmarkers toont die als kleine vlaggetjes op zijn bovenrand. Sleep een vlaggetje zijwaarts om de marker te verplaatsen.

### Als Auto-warp het verkeerde tempo kiest

Auto-warp leest het tempo eerst uit de bestandsnaam (`loop_140bpm.wav`), anders uit de audio. Alleen uit de audio kan het op een verwant tempo uitkomen in plaats van het juiste: half of dubbel (70 in plaats van 140 BPM), of twee derde of drie halve (een shuffle die als recht wordt gelezen). De clip speelt dan twee keer zo snel, half zo snel of uit de maat. Om dat te herstellen open je de clip in de audio-editor (`Sample bewerken` in het menu van de clip), zet je in zijn menu `Warp-markeringen › Warp-markeringen tonen` aan en klik je met rechts in de warpbaan boven de golfvorm op de eerste downbeat. Dezelfde opdrachten staan onder `Warp-markeringen`:

- `Warp from here (start at … BPM)` warpt opnieuw, uitgaande van het tempo van het project. Zet het projecttempo eerst op het echte tempo van de loop als je dat weet.
- `Warp … BPM from here` zet de markers recht in het tempo van het project, zonder analyse. Gebruik het voor een loop die op een klik is gespeeld.
- `Warp as …-bar loop` past het hele bestand op zoveel maten. Gebruik het voor een loop die precies 1, 2, 4 of 8 maten lang is.
- `Hier 1.1.1 instellen` verschuift het begin van de maat naar de marker, als het tempo klopt maar de clip een halve tel verschoven begint.

`Alle warp-markeringen verwijderen` en `Ctrl+Z` brengen de clip terug naar hoe hij was.

## De menu's Edit en Select

Het menu van de Playlist heeft een submenu `Bewerken` en een submenu `Selecteren`. `Bewerken` bevat de clipcommando's: knippen, kopiëren en plakken, `Naar links schuiven`, `Naar rechts schuiven`, `Omhoog schuiven`, `Omlaag schuiven`, `Uniek maken`, `Uniek maken als sample`, `Ruimte invoegen`, `Ruimte verwijderen`, de samenvoegcommando's en de fade-opties. `Selecteren` heeft `Selecteren op geselecteerde bron` (`Shift+C`), `Selectie omkeren` (`Shift+I`), `Deselecteren` (`Ctrl+D`), de gemute en de overlappende clips, en `Magische lasso`. Met `Magische lasso` aan beweeg je de muis in een lus om clips heen, zonder een knop in te drukken, om ze te selecteren.

## Tracks

In de kop van een track selecteert klikken, voegt `Ctrl`+klikken toe of haalt weg, selecteert `Shift`+klikken een reeks en opent rechtsklikken het trackmenu. `Shift`+wiel verplaatst de track omhoog of omlaag. Het lampje van de track mute hem (klikken) of zet hem solo (`Ctrl`+klikken of rechtsklikken). Sleep de deler tussen twee tracks om er één in grootte te wijzigen, of `Shift`+slepen om ze allemaal aan te passen.

Gewoon slepen aan de kop van een track verplaatst de track omhoog of omlaag, samen met zijn groep; naar rechts of links gesleept gaat hij een groep in of uit. Dit is `Een trackkop slepen verplaatst de track (LYNX)` in Settings › LYNX extras, standaard aan. FL Studio doet niets bij dat slepen, en met de extra uit verplaatst alleen `Alt`+slepen een track. `Alt+Up` en `Alt+Down` verplaatsen de geselecteerde tracks.

Met `Playlist-tracks koppelen aan mixertracks` aan gaan de mute van een track en de schakelaar van zijn mixertrack samen: de ene muten mute ook de andere, zodat beide altijd dezelfde toestand tonen.

`Beeld` in het menu van de Playlist kiest wat de trackkoppen tonen: `Bediening op audiotracks tonen`, `Niveaus op audiotracks tonen` en `Niveaus op instrumenttracks tonen`.

`Trackmodus` in het trackmenu maakt van een track een `Niet toegewezen`, een `Audiotrack` of een `Instrumenttrack`, zoals in FL Studio. `Audiotrack` toont eerst `Nieuwe mixertrack(s)` en daarna elke mixerinsert op nummer en naam. De keuze geldt voor alle geselecteerde tracks. `Instrumenttrack` heeft `Bestaand kanaal gebruiken`, `Meer plug-ins...` en de lijst instrumenten van het Channel rack.

De `+` linksboven in de trackkoppen opent dezelfde keuzes voor een nieuwe track: `Audiotrack toevoegen`, `Meer plug-ins...` en de instrumenten. Een rechtsklik op `+` voegt meteen een audiotrack toe.

## Patternblokken

Met `Patternblokken (huidig project)` aan in het menu van de Playlist heeft een onderdeel onder de tracks één rij per pattern. Daar plaatst het Potlood één blok en sleept het langs zijn rij, schildert de Kwast blokken en wist de Gum ze. Rechtsklikken wist met elk gereedschap.

## Liniaal, loop en markers

- Klik op de liniaal om de songpositie in te stellen.
- Met rechts slepen, `Ctrl`+slepen of dubbelklikken-en-slepen op de liniaal maak je een tijdselectie, die ook de loop is. `Shift`+slepen verplaatst haar.
- `Ctrl+Ins` voegt de lengte van de tijdselectie in over alle tracks, `Ctrl+Del` verwijdert haar.
- `Alt+T` voegt een marker toe. Klik op een marker om ernaartoe te springen.
- `Ctrl`+wiel zoomt, `Alt`+wiel wijzigt de trackhoogte.
- De strook boven de liniaal toont de hele song. Sleep hem om te scrollen, of sleep de randen van zijn venster om te zoomen. Gewoon klikken doet daar niets, zodat een klik die voor de liniaal bedoeld was de weergave niet kan verschuiven.

### Bestandsmarkers in audioclips

Een WAV-bestand kan markers bevatten die een ander programma erin heeft gezet, zoals cuepunten, benoemde regio's, een loop en tempo-informatie. LYNX SHARE leest ze wanneer het bestand een `.wav` is:

- **Cuepunten** worden getoond als kleine vlaggetjes bovenop de audioclip met een dunne lijn door de clip: oranje voor een marker, blauw voor het begin van een regio en donkerder blauw voor het einde. Hun namen komen uit het bestand. Wijs een vlaggetje aan en de hintbalk noemt de naam.
- **Regio's** zijn cuepunten met een lengte. Klik met rechts op de clip en open `Regio › Regio selecteren`: de lijst heeft `Volledig` en elk cuepunt met zijn naam, en als je er een kiest wordt dat deel van de clip geselecteerd.
- `Markers van het bestand naar de Playlist kopiëren` in het menu van de clip voegt de markers van het bestand toe aan de eigen markers van de Playlist (`Alt+T` voegt er met de hand een toe).
- De **loop** van het bestand (de eerste in zijn `smpl`-chunk) wordt de loop van de sample. Ook de **tempo**-informatie (de `acid`-beats) en het aantal slices van FL worden gelezen.

Wanneer je een WAV exporteert, schrijven de vakken `Tempo-informatie`, `Loopmarkeringen` en `Playlistmarkeringen` van het exportvenster ze terug in het bestand: de Playlist-markers als cuepunten met hun namen, de loop en het tempo. Zie [Exporteren](/wiki/exporting/).

Wat niet wordt gelezen: markers in andere bestandstypen (AIFF, FLAC, MP3 enzovoort), in WAV-bestanden waarvan de naam niet op `.wav` eindigt, of in 64-bit-WAV-bestanden (RF64); en de broadcast time reference en `iXML`-gegevens. Zulke bestanden spelen wel af, maar zonder hun markers.

## Automatisering

Klik met rechts op een knop of fader en kies `Automation clip maken`. De clip verschijnt in de Playlist. Sleep met het Potlood de punten ervan en klik op de curve om er een toe te voegen. Automatiseringsbanen onder tracks zijn optioneel en staan standaard uit. Zie [Automation](/wiki/automation/).

Klik met rechts op een punt voor zijn menu. De lijst `Modus` heeft de 13 curvemodi van FL Studio voor het segment dat bij dat punt eindigt: `Smooth`, `Hold`, drie enkele curves, drie dubbele curves, `Halve sinus`, `Trap`, `Vloeiende trap`, `Puls` en `Golf`. Een nieuw punt neemt de laatst gebruikte modus. Modi worden uit .flp-bestanden gelezen en ernaar geschreven.

## Arrangementen

Het arrangementvak in de werkbalk wisselt tussen arrangementen. Een project kan er meerdere hebben.

## Toetsen

| Commando | Toets | Wat het doet |
|---|---|---|
| Alles selecteren | `Ctrl+A` | Selecteert elke clip |
| Kopiëren, knippen, plakken | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Kopieert, knipt of plakt clips |
| Dupliceren | `Ctrl+B` | Dupliceert de selectie |
| Verwijderen | `Del` | Verwijdert de geselecteerde clips |
| Ripple-verwijdering | `Shift+Del` | Verwijdert de geselecteerde clips en sluit de gaten |
| Ripple-bewerking | `Shift+S` | Zet ripple-bewerking aan of uit |
| Mute, unmute | `Alt+M` / `Shift+Alt+M` | Mute of unmute de geselecteerde clips |
| Clips verschuiven | `Shift+Left` / `Shift+Right` | Verplaatst de geselecteerde clips één snapstap |
| Naar een andere track verschuiven | `Shift+Up` / `Shift+Down` | Verplaatst de geselecteerde clips één track |
| Clips nudgen | `Alt+Left` / `Alt+Right` | Verplaatst de geselecteerde clips één schermpixel, zonder snap |
| Tracks verplaatsen | `Alt+Up` / `Alt+Down` | Verplaatst de geselecteerde tracks omhoog of omlaag |
| Snijden | `Ins` | Snijdt de clip onder de muis op de dichtstbijzijnde rasterlijn |
| Uniek maken | `Ctrl+Shift+V` | Maakt de geselecteerde clips uniek |
| Samenvoegen | `Ctrl+G` | Voegt patternclips samen |
| Stretch | `Shift+M` | Schakelt Stretch voor het aanpassen van audioclips |
| Tijd invoegen | `Ctrl+Ins` | Voegt de lengte van de tijdselectie in over alle tracks |
| Tijd verwijderen | `Ctrl+Del` | Verwijdert de tijdselectie over alle tracks |
| Marker toevoegen | `Alt+T` | Voegt een marker toe |
| Zoom | `PageUp` / `PageDown` | Zoomt in of uit |
| Passend zoomen | `Shift+4` | Zoomt zodat alles zichtbaar is |
| Maximaliseren | `Enter` | Maximaliseert of herstelt de Playlist |

## Goed om te weten

- De Playlist hoor je alleen in de Song-modus. In de Pattern-modus speelt `Space` het huidige pattern, wat er ook op de tracks staat.
- `Beeld › Indeling › Clipstart (Ableton Live)` voegt naast de Playlist een raster van clips en scenes toe. Het is optioneel. Zie [Lay-outs](/wiki/layouts/).
- Bij meerdere overlappende automatiseringsclips op één regelaar kan de keuze welke speelt afwijken van die van FL Studio (releasenotities van 0.1.25).
- Zoals in FL Studio speelt een pattern vanuit één clip tegelijk. Wanneer een latere clip van hetzelfde pattern begint, op welke track dan ook, start de eerdere clip vanaf daar geen noten meer. Clips van verschillende patterns spelen samen. Dit geldt in nieuwe projecten en FL Studio-projecten. Een .lynx-project dat vóór 0.1.27 is opgeslagen, blijft elke clip volledig afspelen.
- Een tempo dat door een gekoppelde MIDI-controller wordt verschoven, wijzigt de grootte van audioclips niet.
- Op Linux heeft video FFmpeg nodig.

## Gerelateerd

- [Channel Rack](/wiki/channel-rack/)
- [Automation](/wiki/automation/)
- [Opnemen](/wiki/recording/)
- [Exporteren](/wiki/exporting/)
- [Lay-outs](/wiki/layouts/)
- [Stretch- en warpmodi](/wiki/stretch-and-warp-modes/)
