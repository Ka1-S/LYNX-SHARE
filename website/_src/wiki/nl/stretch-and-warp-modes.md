---
source: 548099bc59
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Om een sample op een ander tempo af te spelen zonder de toonhoogte te veranderen, rekt LYNX SHARE het uit. Daarvoor zijn er meerdere manieren, en elke past bij een ander geluid. Het resultaat wordt op de achtergrond gerenderd en in een cache bewaard, dus het eerste afspelen na een wijziging kan even duren.

## Waar je de modus kiest

| Waar | Welke modi het toont |
|---|---|
| Het venster Channel settings, sectie `Time-stretching`, het vak `Modus` | `Resamplen`, `Algemeen`, `Drums / transiënten`, `Zang / mono`, `Tellen`, `Tonen`, `Textuur`, `Complex` |
| De clipweergave van een audioclip in de [Clip-launch-lay-out](/wiki/layouts/), het vak voor de warpmodus | `Tellen`, `Tonen`, `Textuur`, `Re-Pitch`, `Complex`, `Complex Pro`, en onder een lijn `Algemeen`, `Drums / transiënten`, `Zang / mono` |
| `Extra › Macro's › Alle audioclipkanalen omzetten naar` en `Geselecteerde audioclipkanalen omzetten naar` | `Resamplen`, `Algemeen`, `Drums / transiënten`, `Zang / mono`, `Tellen`, `Tonen`, `Textuur`, `Complex` voor alle of voor de geselecteerde audioclips |

In de Clip-launch-lay-out zet de knop `Warp` het volgen van het tempo aan of uit. Als hij uit staat, speelt de sample op zijn eigen snelheid. Een wijziging van de modus daar geldt alleen voor die clip: als andere clips dezelfde audio spelen, krijgt hij zijn eigen kopie.

## De modi

| Modus | Het best voor | Opmerkingen |
|---|---|---|
| `Resamplen` (`Re-Pitch` in de clipweergave) | Geluiden waarbij een toonhoogteverandering niet erg is, zoals een vertraging in tapestijl, risers of geluidseffecten | Snelheid en toonhoogte veranderen samen. Geen rekartefacten en het lichtst voor de CPU |
| `Algemeen` | Complete mixen, akkoorden, pads, alles met veel geluiden tegelijk | De allroundmodus van FL. Geïmporteerde FL-songs met een keep-pitch-sample spelen er meestal in |
| `Drums / transiënten` | Drumloops en percussieve geluiden, plucks | Houdt aanzetten scherp. Gebruik het in plaats van `Algemeen` als je een drumloop flink versnelt |
| `Zang / mono` | Eén stem of één instrument, zoals een gezongen lijn of een bas | Soepel voor losse geluiden. Niet voor complete mixen |
| `Tellen` | Ritmische loops met duidelijke hits | Knipt de audio in stukjes en verplaatst de stukjes. Instellingen: `Behouden` (waar geknipt wordt: op de transiënten of op een raster van 1 maat tot 1/32), `Loop Off / Loop Forward / Loop Back-and-Forth` voor wat de opening vult bij vertragen, en `Transiënt-envelop` (een fade over elk stukje) |
| `Tonen` | Enkele melodielijnen, bas, soloinstrumenten | Afgestemd op toonhoogtegeluid. Instelling: `Korrelgrootte` |
| `Textuur` | Pads, ambience, ruisachtige of complexe geluiden, creatieve effecten | Een granulaire rek. Instellingen: `Korrelgrootte` en `Flux` (hoeveel de timing van de grains willekeurig varieert) |
| `Complex` | Complete songs en gemengd materiaal | De algemene modus voor hele mixen. Hij kan drumhits afzwakken bij grote rek |
| `Complex Pro` | Complete songs als je ze ook transponeert | Voegt `Formanten` toe (hoeveel van het stemkarakter behouden blijft bij transponeren) en `Envelope`. Alleen in de clipweergave |

## Tips

- Begin met de modus die bij het geluid past. Als het resultaat uitsmeert, probeer dan de volgende in de tabel.
- Een kleine tempowijziging (ongeveer 10 procent in beide richtingen) werkt in bijna elke modus. Bij grote rek zie je de verschillen.
- Voor een drumloop die tot twee keer de snelheid is versneld, houden `Drums / transiënten` of `Tellen` zich beter staande dan `Algemeen`.
- `Re-Pitch` heeft geen eigen transpositie, omdat de toonhoogte de snelheid volgt.
- `Textuur` en `Complex Pro` hebben een instelling `Classic` en een `Gemeten` voor ouder en nieuwer gedrag. Een project dat vóór 0.1.30 is opgeslagen, houdt `Classic`. Nieuw werk gebruikt `Gemeten`.

## Als het tempo half of dubbel wordt gelezen

Een tempodetector kan een loop op de helft of het dubbele van de echte snelheid horen: een beat van 140 BPM gelezen als 70 BPM, of een groove van 85 BPM gelezen als 170 BPM. De clip volgt het project dan op de verkeerde snelheid, en de tellen vallen op elke tweede rasterlijn of ertussen.

- In `Sample analyseren` (`Extra › Sample analyseren...`) halveren of verdubbelen `÷2` en `×2` naast het tempo de waarde voordat je die gebruikt.
- `Tempo detecteren` vraagt in welk tempobereik de sample waarschijnlijk zit. Kies het bereik met het echte tempo, of typ het tempo in.
- `Auto-warp` neemt eerst een tempo uit de bestandsnaam, zoals `loop 140 bpm`. Zonder dat wordt een loop tot een minuut gelezen als 1, 2, 4, 8 of meer tellen, het aantal dat het dichtst bij het projecttempo komt. Zet dus het projecttempo dicht bij dat van de loop, of zet het tempo in de bestandsnaam, voordat je het uitvoert. Vallen de markers nog op elke tweede tel, maak het dan ongedaan met `Ctrl+Z`, verbeter het tempo en voer het opnieuw uit.

## FL Studio-modi en projecten

FL Studio toont meer rekmodi dan LYNX SHARE. In een project uit FL Studio houdt een audioclip zijn modusnaam en gaat ongewijzigd terug naar de `.flp`, maar hij speelt met de dichtstbijzijnde modus van LYNX SHARE: de algemene als `Algemeen`, de drum- of transiëntmodi als `Drums / transiënten`, de mono- of spraakmodi als `Zang / mono`. De slicemodi spelen als `Drums / transiënten`. Het geluid is niet identiek aan dat van FL Studio zelf, omdat de engine anders is.

Live-sets behouden de warpmodus en warpmarkers van elke clip via `.als`-import en -export, zie [Overstappen van Ableton Live](/wiki/coming-from-ableton/) en [Projecten importeren](/wiki/importing-projects/).

## Gerelateerd

- [Playlist](/wiki/playlist/)
- [Channel Rack](/wiki/channel-rack/)
- [Overstappen van Ableton Live](/wiki/coming-from-ableton/)
