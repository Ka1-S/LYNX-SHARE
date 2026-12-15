---
source: 8bdc0bcf95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Het venster Opname vraagt wat er opgenomen moet worden: audio, noten en automatisering, alles, of audio in de audio-editor](/assets/img/wiki/record-dialog.webp)

De opnameknop in het transport, of de toets `R`, zet opnemen aan. De eerste keer vraagt een venster wat je wilt opnemen. Audio gaat als audioclips naar de [Playlist](/wiki/playlist/). Noten gaan in het huidige pattern. De regelaars die je beweegt worden automatisering.

## Een microfoon of instrument opnemen

1. Open `Opties › Audio-instellingen...` en kies een ingangsapparaat.
2. Open de [Mixer](/wiki/mixer/) (`F9`) en selecteer een lege insert.
3. Klik op het ingangsvak boven de effectslots van de insert en kies een ingang. Stereoparen staan eerst, losse kanalen zijn gemarkeerd met `(mono)`.
4. Klik op de opname-armknop naast het ingangsvak, of op de stip in de rij pictogrammen onder de strip van de insert.
5. Druk op `R` en kies `Audio, in de Playlist als audioclip`.
6. Druk op afspelen als het afspelen niet vanzelf begon, en speel.
7. Druk op stop. De take is een audioclip op de Playlist.

`Shift+R` doet stap 4 tot 6 met één toets: het armt de geselecteerde insert, neemt alleen audio op en start het afspelen. Druk er nogmaals op om te stoppen.

Een gearmde insert heeft geen ingang nodig. Zonder ingang neemt hij de audio op die erheen wordt gestuurd (samples, instrumenten, andere inserts), op de positie die in het menu van het ingangsvak is gekozen, standaard `Na de EQ`, zodat je een insert naar een clip kunt bouncen terwijl je luistert. Met ook een ingang bevat de take de ingang en de gestuurde audio samen, zoals in FL Studio.

Wanneer je een ingang kiest voor een insert die meer opneemt dan alleen die ingang (andere kanalen die er naartoe sturen worden ook opgenomen), vraagt LYNX SHARE, zoals FL Studio doet, of hij moet omschakelen naar `Alleen externe ingang`. Antwoord `Ja` om de ingang alleen op die insert op te nemen.

## Audio-opname met één klik

`Extra › Audio opnemen met één klik` start een take in één stap, zoals in FL Studio. Het werkt op de geselecteerde mixerinsert. Met de Master of niets geselecteerd neemt het de eerste insert met een ingang, of anders een vrije insert.

| Commando | Wat het doet |
|---|---|
| `In de Edison-audio-editor/-recorder` | Zet Edison op de insert, ingesteld om op te nemen wanneer het afspelen begint, en start het afspelen. Zie [Mixer](/wiki/mixer/) |
| `In de playlist als audioclip` | Schakelt over naar Song-modus, armt de insert, vraagt om zijn ingang als hij er geen heeft, en start opname en afspelen. Inserts die al gearmd zijn nemen op zoals ze zijn |

## Wat het venster Opname biedt

| Keuze | Wat het doet |
|---|---|
| `Audio, in de Playlist als audioclip` | Armt de geselecteerde mixerinsert en vraagt om de ingang als hij er geen heeft |
| `Noten en automatisering` | Neemt noten op van een MIDI-keyboard of het typetoetsenbord, en de regelaars die je beweegt |
| `Alles` | Noten, automatisering en audio van de gearmde inserts |
| `Audio, in de audio-editor` | Neemt de ingang op in een nieuwe audio-editor terwijl het nummer speelt |

Vink `Niet meer vragen` aan om je keuze te houden. Klik daarna met rechts op de opnameknop voor het opnamefilter: `Automatisering`, `Noten`, `Audio`, `Clips`, en `Vragen wat er opgenomen moet worden wanneer de opname begint` om het venster terug te halen.

## Het ingangsvak van een insert

![De Mixer met insert 3 gearmd en zijn ingangsvak ingesteld op ingangen 1 en 2](/assets/img/wiki/mixer-input.webp)

| Instelling | Wat het doet |
|---|---|
| `Bron audio-ingang` | De apparaatingang die deze insert afspeelt en opneemt, of `(geen)` |
| `Opnemen` | Waar de take wordt afgetapt: `Alleen externe ingang`, `Externe en mixeringang`, `Na de effecten`, `Na de EQ`, `Na niveau en panning` of `Na de track` |
| `Ook de droge ingang als tweede take opnemen (LYNX)` | Bewaart de onbewerkte ingang naast een bewerkte take |
| `Externe ingang monitoren` | `Uit`, `Indien gearmd`, `Auto (indien gearmd, niet tijdens afspelen)` of `Aan` |
| `Record safe (kan niet worden gearmd)` | Beschermt de insert ertegen per ongeluk gearmd te worden |

## Noten opnemen

Noten komen van een MIDI-keyboard, het typetoetsenbord (`Ctrl+T`) of het aanraaktoetsenbord, en gaan naar de geselecteerde kanalen in het huidige pattern. Zie [MIDI-controllers](/wiki/midi-controllers/).

- `Opgenomen noten mengen` (`Ctrl+B`) kiest tussen overdub en vervangen. Aan: nieuwe noten voegen zich bij de noten van het pattern. Uit: de oude noten van een opgenomen kanaal worden gewist.
- `Opgenomen noten kwantiseren op de globale snap` staat in de opname-opties.
- `Stapinvoer` (`Ctrl+E`) werkt als het transport stilstaat: elke noot die je speelt gaat een snapstap na de andere in het pattern. Net als in FL Studio slaat `Numpad *` een stap over (een rust) en gaat `Numpad /` er een terug. Houd een noot vast en druk op `Numpad *` om hem elke keer een stap langer te maken. Ook het sustainpedaal slaat een stap over. Zie [Stapinvoer](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `MIDI vastleggen` (`Ctrl+Shift+Alt+R`) zet de noten die je net speelde in het pattern, ook al stond opnemen uit. Zie [Vang op wat je net speelde](#capture-what-you-just-played).
- Het sustainpedaal (CC 64) en het sostenutopedaal (CC 66) houden de noten vast die je speelt, en een opgenomen noot duurt tot het pedaal omhoogkomt. Een Layer-kanaal geeft het pedaal door aan zijn kanalen. Met `Voetpedaal bepaalt het einde van noten` uit in `Opties › MIDI-instellingen...` gaat het pedaal als controller naar de plugins.
- In Song-modus blijven noten die je opneemt in een patternclip die langer is dan zijn pattern staan waar je ze speelde, en het pattern groeit mee. De take wordt niet teruggevouwen over de eerste maten van het pattern. Met `Uitgerekte patternclips herhalen hun pattern (LYNX)` aan komen alleen noten die je speelt over maten waar al noten stonden in de loop.

Regelaars die je tijdens het opnemen beweegt, worden in Song-modus als automation clips geschreven en in Pattern-modus als pattern-events. Zie [Automation](/wiki/automation/).

## Opname-opties

De opties staan in `Opties › Opname` en in het rechtsklikmenu van de opnameknop.

| Opdracht | Toets | Wat het doet |
|---|---|---|
| `Aftellen` | `Ctrl+P` | Uit, 1 maat, 2 maten of 4 maten metronoom voordat de opname begint. `Ctrl+P` schakelt tussen uit en de laatst gekozen lengte. De keuze blijft bewaard wanneer je het programma sluit; een nieuwe installatie start met 1 maat, zoals FL Studio |
| `Metronoom` | `Ctrl+M` | Klik tijdens het afspelen |
| `Wachten op de eerste noot om te starten` | `Ctrl+I` | De opname wacht tot je speelt |
| `Loop-opname` | geen | De opname loopt in een loop in plaats van door te lopen |
| `Audio: punch in/out op de loopregio` | geen | Speelt door de loopregio en houdt alleen de audio erbinnen |
| `Audio: pre-roll` en `post-roll` | geen | Uit, 1, 2 of 4 maten gespeeld vóór de punch-in en na de punch-out |
| `Opnemen start het afspelen` | geen | Opnemen aanzetten drukt ook op afspelen |
| `Inserts ontwapenen wanneer de opname stopt` | geen | Gearmde inserts worden na elke take losgelaten |

`Lage latentie tijdens opnemen` staat in het rechtsklikmenu van de opnameknop en in het insertmenu van de Mixer onder `Opnemen naar schijf`. Het staat standaard uit. Zolang een insert met een ingang gearmd is, of zijn monitoring `Aan` staat, worden de effecten die latentie toevoegen op zijn weg naar de Master gebypasst. Dit verandert alleen wat je hoort: een insert houdt al zijn effecten als de take erachter wordt afgetapt, bijvoorbeeld met `Na de effecten`. De effecten komen terug als de insert niet meer gearmd is.

`Opnames uitlijnen op de audiolatentie` (FL Studio: Latency compensation) zit in hetzelfde menu `Opnemen naar schijf` en staat standaard aan, zoals in FL Studio. Het verschuift elke take terug met de round trip van het audioapparaat, de waarde `Fijnafstelling (samples)` van de audio-instellingen en de vertragingscompensatie van de plugins. Zet het uit om de takes te houden waar ze zijn opgenomen.

`Extra › Opname annuleren` gooit weg wat de huidige opnamedoorgang schreef (de noten, automatisering en audiotakes) en zet opnemen uit. Het afspelen gaat door en de gearmde inserts blijven gearmd.

## Opnemen in clipslots

In de [Clipstart-lay-out](/wiki/layouts/) kunnen takes in het clipraster in plaats van de Playlist, zoals in Ableton Live.

- Armeer een track met zijn arm-knop in de Sessiemixer. Zijn lege slots tonen dan een ronde opnameknop in plaats van het stopvierkant. Klik erop om in dat slot op te nemen.
- `Sessie-opname`, onder het raster, neemt de gearmde tracks op in de geselecteerde scene. Terwijl hun clips spelen, worden nieuwe noten eraan toegevoegd (overdub).
- `Vaste opnamelengte`, in het menu van een leeg slot, beëindigt een opname in een slot na 1 of meer maten, en de clip speelt door. `Uit` neemt op tot je stopt.

## Loopopname en takes

Met `Loop-opname` aan loopt de opname over de loopregio in Song-modus, of over het pattern in Pattern-modus. Met uit loopt de opname gewoon door.

Elke doorgang van een audioloopopname komt op de volgende vrije Playlist-track, en de tracks vormen een groep. Twee schakelaars in het menu `Opnemen naar schijf` van de Mixer bepalen dat, allebei standaard aan zoals in FL Studio: `Loop-opnames groeperen` zet de latere doorgangen in de groep van de eerste, en `Playlisttracks automatisch benoemen` geeft ze de tracknaam en kleur van de eerste doorgang. Ze gelden zolang `Automatisch audioclip maken` aan staat. `Opgenomen noten mengen` bepaalt wat er speelt nadat je stopt: uit mute elke doorgang, aan speelt ze allemaal. Klik met rechts op een track van de groep en kies `Comp maken van deze takes` om uit de doorgangen één take te bouwen. `Na loopopname speelt alleen de laatste doorgang` in de opname-opties gaat terug naar één track.

## Klik en aftellen

### De metronoom

De metronoomknop in de werkbalk (of `Ctrl+M`) klikt op elke tel terwijl het nummer speelt. De eerste tel van elke maat klinkt twee halve tonen hoger.

Klik met rechts op de knop om het geluid te kiezen: `Hi-hat`, `Tik`, `Piep`, `Cowbell` of `Puls`. Als FL Studio is geïnstalleerd, worden de eigen klik-samples ervan gebruikt; anders speelt LYNX SHARE geluiden met dezelfde lengte en hetzelfde niveau. Het volume is `Opties › Metronoomvolume`. De klik is nooit deel van een export of een bounce.

Om de klik alleen naar een koptelefoon of via een andere insert te sturen, open je `Opties › Audio-instellingen...` en stel je `Metronoomtrack` in bij het Mixer-gedeelte in. `---` is de Master.

In de Clipstart-lay-out heeft hetzelfde menu ook `Alleen tijdens opnemen inschakelen`.

Er is nog geen accent per tel en er zijn nog geen onderverdelingen.

### Het aftellen

Een aftelling geeft je maten klik voordat de opname begint, zodat je het tempo kunt voelen.

1. Klik op de aftelknop, of klik er met rechts op, en kies `1 maat`, `2 maten` of `4 maten` (of `Uit`). `Ctrl+P` schakelt tussen uit en de laatst gekozen lengte.
2. Druk op Opnemen en daarna op Afspelen.
3. De klik speelt tijdens het aftellen, ook als de metronoom uit staat, en daarna begint de opname precies op de volgende maat. Een aftelling van 1 maat bij 120 BPM in 4/4 is vier klikken en 2 seconden.

De lengte van het aftellen is op de sample nauwkeurig en de take wordt exact geplaatst, zodat de opgenomen audio op het raster ligt.

### De aftelvangst: een beetje te vroeg spelen

Je begint vaak een haartje te vroeg. Met de vangst aan wordt een noot die vlak voor tel één wordt gespeeld naar tel één verplaatst, in plaats van vóór het begin van het nummer te belanden. Noten die tijdens het aftellen worden gespeeld, gaan niet verloren.

Klik met rechts op de opnameknop en open `Noten die net voor de start gespeeld worden gaan op de start`:

| Keuze | Een noot tot zo lang vóór het begin schuift erop |
|---|---|
| `Uit (echte timing behouden)` | niets verschuift |
| `1/32 noot` | een 1/32-noot |
| `1/16 noot` | een 1/16-noot (standaard) |
| `1/8 noot` | een 1/8-noot |
| `1/4 noot` | een kwartnoot |

Eerdere noten houden hun echte plaats. In Song-modus wordt een noot die vóór het begin van het nummer wordt gespeeld weggelaten. In Pattern-modus neemt een eerdere noot zijn plaats in de patternloop in, alsof het pattern eerder had gespeeld. Een noot die je over het begin heen vasthoudt, eindigt aan het einde van de loop. De vangst geldt alleen voor noten, niet voor audio.

## Hoor jezelf tijdens het opnemen

Monitoren betekent dat je de ingang (je microfoon of gitaar) via de speakers of koptelefoon hoort terwijl je speelt. Gebruik een koptelefoon, anders hoort de microfoon de speakers.

### Kies wanneer je het hoort

Elke mixerinsert heeft een monitorinstelling. Klik met rechts op het ingangsvak van de insert in de [Mixer](/wiki/mixer/) en kijk onder `Externe ingang monitoren`:

| Modus | Je hoort de ingang |
|---|---|
| `Uit` | nooit |
| `Indien gearmd` | zolang de insert gearmd is. Dit is de standaard voor nieuwe inserts |
| `Auto (indien gearmd, niet tijdens afspelen)` | wanneer de insert gearmd is en je opneemt of stilstaat, maar niet terwijl het nummer speelt zonder op te nemen |
| `Aan` | altijd |

Het commando `Ingangsmonitoring aan/uit (geselecteerde mixertrack)` schakelt de geselecteerde insert tussen `Aan` en zijn eerdere modus. Het heeft standaard geen toets; wijs er een toe in [Sneltoetsen](/wiki/shortcuts/) of start het vanuit het commandopalet. Een hint vertelt je de nieuwe modus. Projecten die zijn opgeslagen voordat `Indien gearmd` de standaard werd, houden hun instelling `Auto`.

Als de Master een ingang heeft en een insert met dezelfde kanalen ook, zou je de ingang dubbel horen. LYNX SHARE waarschuwt je wanneer je dat instelt.

### Houd de vertraging klein

Wat je hoort is de ingang nadat hij door de effecten van de insert is gegaan. Effecten die tijd nodig hebben om te werken (sommige compressors, lineair-fase-EQ's, plugins die vooruitkijken) voegen vertraging toe. Zingen met die vertraging is moeilijk.

Zet `Lage latentie tijdens opnemen (slaat effecten over die latentie toevoegen op inserts die opnameklaar staan of worden beluisterd)` aan. Het staat in het rechtsklikmenu van de opnameknop en in het insertmenu van de Mixer onder `Opnemen naar schijf`. Het staat standaard uit. Zolang het aan staat:

- Slaat een gearmde insert, of een met monitoring `Aan`, de effecten over die latentie toevoegen, zodat je je ingang met bijna geen vertraging hoort.
- Toont een overgeslagen effect een oranje lampje. Houd de muis erboven en de hint zegt hoeveel milliseconden het toevoegt.
- Komen de effecten terug wanneer je de insert niet meer armt.

Dit verandert wat je hoort, niet wat er wordt opgenomen. Wordt de take na de effecten afgetapt (bijvoorbeeld `Na de effecten`), dan heeft de take ze nog steeds.

Verlaag ook de buffergrootte in `Opties › Audio-instellingen...` zo ver als je computer toelaat; zie [Audio instellen](/wiki/audio-setup/). De lage-latentieschakelaar van LYNX SHARE is één globale schakelaar, geen vlag per track zoals in FL Studio.

## Punch- en loopopname

### Punch in en out: één frase repareren

Met punchen vervang je één deel van een take zonder de rest aan te raken. Speel door het nummer heen, en alleen de audio binnen een regio wordt bewaard.

1. Zet de loopregio op de [Playlist](/wiki/playlist/) over het deel dat je opnieuw wilt doen.
2. Zet in het rechtsklikmenu van de opnameknop `Audio: punch in/out op de loopregio (speelt er doorheen, bewaart alleen de regio)` aan. De punchknop van de werkbalk doet hetzelfde.
3. Optioneel: zet `Audio: pre-roll (speelt vóór de punch-in of de startpositie)` en `Audio: post-roll (speelt na de punch-out en stopt dan)` op Uit, 1, 2 of 4 maten. Met de pre-roll hoor je de muziek voordat je inzet.
4. Arm een insert en druk dan op Opnemen en Afspelen.

Het nummer speelt tot aan de regio. De audioclip die je krijgt is precies de regio, geen sample meer, en de opname stopt vanzelf na de post-roll.

De punchpunten zijn de uiteinden van de loopregio; er zijn nog geen aparte punchmarkers.

Punch- en loopopname werken samen: punch de loopregio en zet `Loop-opname` aan om meerdere pogingen voor één frase te krijgen; zie [Loopopname en takes](#loop-recording-and-takes). De schakelaar `Aftellen` geldt ook; zie [Klik en aftellen](#click-and-count-in).

## Vang op wat je net speelde

Je speelt wat op het keyboard, speelt iets geweldigs en merkt dat opnemen uit stond. `MIDI vastleggen` haalt het terug. LYNX SHARE onthoudt de noten die je speelt, zodat ze niet verloren gaan.

Start het vanuit het item `MIDI vangen: de net zonder opname gespeelde noten in het pattern` van het rechtsklikmenu van de opnameknop, of druk op `Ctrl+Shift+Alt+R`. Het werkt met een MIDI-keyboard, het typetoetsenbord en het aanraaktoetsenbord.

### Waar de noten heen gaan

| Lay-out | De noten gaan naar |
|---|---|
| Pattern- en Song-modus | het huidige pattern, waar je ze speelde |
| [Clipstart-lay-out](/wiki/layouts/) met het clipraster zichtbaar | de gearmde track (of de geselecteerde track van het raster als er geen gearmd is). Als die track een clip speelt, worden de noten eraan toegevoegd. Anders begint een nieuwe clip in het slot van de geselecteerde scene en wordt direct gelanceerd |

Een hint zegt hoeveel noten zijn gevangen, of `nothing to capture (play some notes first, without recording)`. Eén keer `Ctrl+Z` maakt de hele vangst ongedaan.

### Tempo in het clipraster

Als het transport stilstaat wanneer je in het clipraster vangt, leest LYNX SHARE het tempo uit de frase die je speelde, zoals Ableton Live doet. Het heeft minstens drie noten nodig; met minder blijft het projecttempo. In Pattern- en Song-modus wordt het tempo nooit veranderd.

### Goed om te weten

- `Automatisering vastleggen` (in hetzelfde menu) doet hetzelfde voor knop- en faderbewegingen die je net maakte: ze worden automatisering.

## De beste take comppen

Comppen betekent dat je uit meerdere takes één goede uitvoering bouwt. Zing een couplet vier keer en houd dan de beste regel van elke doorgang. LYNX SHARE doet dit met take-lanes, en het resultaat is een gewone audiotrack.

### Zet de takes op lanes

Neem op met `Loop-opname` aan (zie [Loopopname en takes](#loop-recording-and-takes)). Elke doorgang komt op een eigen Playlist-track, en de tracks vormen een groep. Klik met rechts op een ervan en kies `Comp maken van deze takes`.

Boven de groep verschijnt een nieuwe comptrack. Die speelt om te beginnen de laatste doorgang. De tracks van de groep worden take-lanes, met namen als `Vocal (take 1)`, `Vocal (take 2)`, en ze zijn gemute: alleen de comptrack speelt. Het commando is grijs wanneer de groep geen audio heeft of al een comp heeft.

### Kies stukken: twee manieren

Gebruik wat prettiger voelt. Beide doen hetzelfde.

- **Swipen.** Sleep over de body van een clip op een take-lane, over het deel dat je goed vindt. Het bereik wordt getoond terwijl je sleept en gaat naar de comptrack als je loslaat. Houd `Alt` ingedrukt om te slepen zonder snap. De randen van de clip en `Ctrl` houden hun gebruikelijke taken (formaat wijzigen, kopiëren).
- **Selecteren, dan sturen.** Maak een tijdselectie op de Playlist, klik met rechts op de take-lane en kies `Tijdselectie naar de comp sturen`. De geselecteerde tijd gaat naar de comp, welke lane-clip je ook aanklikt.

Swipen over een deel van een lane waar die take geen audioclip heeft, wist de comp op die plek. Elke swipe is één undo-stap, dus `Ctrl+Z` maakt een slechte keuze ongedaan.

### Klikvrije overgangen

Waar de comp van de ene take naar de andere schakelt, overlappen de twee stukken 5 ms met een equal-power-crossfade (de twee versterkingen volgen een sinus en een cosinus), zodat er geen klik is. Heeft een take na de overgang geen audio meer, dan wordt de fade ingekort zodat hij past.

### Eén take beluisteren

Elke take-lane heeft links in zijn trackrij een kleine auditie-knop. Klik erop en die lane speelt in plaats van de comp. Klik nogmaals om terug te gaan. Er kan maar één lane tegelijk auditie doen, en er wordt niets door opgeslagen.

### Afronden

Als je tevreden bent, klik je met rechts op een track van de groep en kies je `Comp samenvoegen (behoudt wat speelt, verwijdert de take-banen)`. De comptrack houdt zijn clips en de lanes verdwijnen. Tot dan kun je nog van gedachten veranderen.

De compstukken zijn gewone audioclips, dus ze worden opgeslagen in `.lynx` en `.flp` zoals elke andere clip. Take-lanes terugschrijven naar `.als` is nog niet gedaan, dus een geëxporteerde set bevat de comp alleen als clips.

## Waar opnames worden opgeslagen

- Een opgeslagen project bewaart zijn takes in `Audio/Recorded`, naast het projectbestand.
- Een niet-opgeslagen project neemt op in `LYNX/Recordings` in je map Muziek.
- Takes zijn WAV-bestanden met de samplefrequentie van het audioapparaat, 16-bit, 24-bit of 32-bit float. Het formaat (`Bestandsformaat`) en de namen van de takes stel je in onder `Opname` in `Opties › Audio-instellingen...`.
- `Map met opnames openen` staat in het rechtsklikmenu van de opnameknop. `Bestand › Ongebruikte opnames verwijderen en opslaan...` verwijdert takes die het project niet meer gebruikt.

## Goed om te weten

- Een gearmde insert zonder ingang neemt niets op. LYNX SHARE zegt dat en wijst naar het ingangsvak.
- Opnemen weigert te starten als de schijf minder dan 30 seconden ruimte heeft, en waarschuwt onder 10 minuten.
- `Opties › Ingangsaudio opnemen` neemt de eerste twee ingangskanalen op in een nieuwe insert als niets gearmd is.
- Op macOS vraagt het systeem de eerste keer dat je opneemt om toegang tot de microfoon.
- Sluit LYNX SHARE tijdens het opnemen, dan biedt de volgende start aan de herstelde takes op de Playlist te zetten.

## Gerelateerd

- [Audio instellen](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Automation](/wiki/automation/)
- [MIDI-controllers](/wiki/midi-controllers/)
- [Probleemoplossing](/wiki/troubleshooting/)
- [Een hardware-synth bespelen](/wiki/hardware-synth/)
- [Prestatietips](/wiki/performance-tips/)
