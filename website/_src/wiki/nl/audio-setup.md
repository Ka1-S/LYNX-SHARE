---
source: 6da1c6e236
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![De pagina Audio van het venster Instellingen, nog zonder gekozen uitvoerapparaat](/assets/img/wiki/settings-audio.webp)

Op de pagina Audio van het venster Instellingen kies je waar het geluid naartoe gaat en waar opnames vandaan komen. Open haar met `Opties › Audio-instellingen...`. De installatiewizard (`Opties › Installatiewizard (taal, audio, pluginmappen)...`) test de audio-uitvoer ook.

## Geluid krijgen

1. Open `Opties › Audio-instellingen...`.
2. Kies een `Driver`. De opmerking onder het vak zegt waar die driver goed voor is.
3. Kies een `Uitvoerapparaat`.
4. Klik op `Een testgeluid afspelen`.
5. Lees het onderdeel `Status`. Daar staan de draaiende driver, de samplefrequentie en de uitvoerlatentie, of `Er is geen audioapparaat geopend: kies een uitvoerapparaat.`

## Drivers

Het vak `Driver` toont de drivertypen van je systeem.

| Systeem | Driver | Wat het doet |
|---|---|---|
| Windows | Windows Audio (shared) | Andere programma's houden hun geluid. Windows mengt alle programma's in vaste stappen, dus de buffer kan niet kleiner worden dan die stap |
| Windows | Windows Audio (shared, low-latency period) | Gedeeld, maar vraagt Windows om een kortere mengperiode. Slechts enkele drivers ondersteunen dit |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE gebruikt het apparaat alleen. Andere programma's zijn stil zolang het speelt |
| Windows | DirectSound (legacy) | Oud Windows-audiopad met hoge latentie. Voor als de andere niet werken |
| Windows | ASIO | Drivers met lage latentie. Een ASIO-driver van de fabrikant werkt met het eigen apparaat |
| Windows | LYNX ASIO (built in) | De eigen ASIO-driver van LYNX SHARE, voor elk apparaat, voor afspelen en opnemen. Met `Driverinstellingen...` kies je de gedeelde of exclusieve modus en de apparaten |
| macOS | Core Audio | Het eigen audiosysteem, gedeeld met andere programma's |
| Linux | PipeWire (native) | LYNX SHARE praat rechtstreeks met PipeWire. `System default` volgt de uitvoer die in de geluidsinstellingen van het systeem staat |
| Linux | JACK / PipeWire | Voor een draaiende JACK-server, of PipeWire met `pipewire-jack` |
| Linux | ALSA | Praat met de geluidskaart. `default` of `pipewire` delen het apparaat, een `hw:`-apparaat neemt de kaart alleen voor LYNX SHARE |

Op Linux opent de eerste start de eerste van PipeWire, JACK en ALSA die apparaten heeft. Een opgeslagen keuze blijft bewaard.

`JACK / PipeWire` heeft een draaiende JACK-server nodig (jackd of jackdbus), of PipeWire met `pipewire-jack`. Kies `ALSA` en een `hw:`-apparaat voor de laagste latentie rechtstreeks naar de geluidskaart. De Linux-gids, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), bevat de details: de instelling van realtime-prioriteit, de opmerking over Flatpak (die heeft geen losstaande JACK-client) en hoe LYNX SHARE in de tools van PipeWire verschijnt.

## De instellingen op de pagina

| Instelling | Wat het doet |
|---|---|
| `Driver` | Het drivertype, uit de tabel hierboven |
| `Uitvoerapparaat` | Waar de Master afspeelt |
| `Invoerapparaat` | De bron voor audio-opname en voor de ingangen van Mixer-inserts. Standaard `(geen)` |
| `Samplefrequentie` | De frequenties die het apparaat aanbiedt |
| `Buffergrootte` | De groottes die het apparaat aanbiedt, elk met de latentie in milliseconden. Kleinere buffers reageren sneller als je speelt. Grotere geven de CPU meer ruimte, met minder geknetter |
| `Driverinstellingen...` | Opent het eigen venster van de driver (ASIO-drivers) |
| `Een testgeluid afspelen` | Speelt een testgeluid af via het uitvoerapparaat |
| `Ingangsaudio opnemen` | Neemt de eerste twee ingangskanalen op in een nieuwe insert als er geen insert gearmd is |
| `Bestandsformaat` | Opnames zijn WAV 24-bit of WAV 32-bit float, met de samplefrequentie van het apparaat |
| `De round trip meten` | Speelt 8 klikken van de `Ping-uitgang` naar de `Ping-ingang` via een kabel of loopback en meet de vertraging, zodat takes landen waar je ze speelde. Komen de klikken te zacht terug (bijvoorbeeld via een koptelefoonuitgang die bijna helemaal dicht staat), dan volgt 3 seconden lang een zachte ruis en wordt de vertraging daaruit bepaald |
| `Opnieuw meten telkens als het apparaat opent` | Voor een loopback die aangesloten blijft: de round trip kan bij elke start van een driver een beetje veranderen, dus de meting loopt opnieuw een seconde nadat het apparaat opent. Standaard uit, omdat het de klikken op de ping-uitgang afspeelt |
| `Fijnafstelling (samples)` | Verschuift elke nieuwe take. Positief is eerder op de Playlist |
| `Metronoomtrack` | De Mixer-track waarlangs de metronoom speelt. `---` is de Master. De klik zit nooit in een export |
| `Afgekapte noten spelen bij transport` | Speelt noten af die de startpositie kruisen |
| `Plug-ins resetten bij transport` | Wist de staarten van de effecten als het afspelen begint of springt |

## Vooruit renderen

`Vooruit renderen (minder CPU bij kleine buffers)` staat standaard aan. Het staat in het onderdeel `CPU` van de pagina Audio, samen met `Smart disable` en de multithreading-opties. Het is een extra van LYNX SHARE, geen instelling van FL Studio.

Een kleine buffer is goed om te spelen, maar laat de computer erg weinig tijd voor elk stukje geluid. Een zwaar project kan dan kraken, ook al is de gemiddelde belasting laag. Render ahead geeft de trage delen meer ruimte.

Als het aan staat, worden de delen van het project die niemand live speelt iets eerder gerenderd, op een andere thread, en in een wachtrij gezet. De audiocallback, de code die het geluidsapparaat aanroept, hoeft dan alleen het live deel te spelen en te mengen wat klaar is. Het geluid is bit voor bit hetzelfde als zonder. Alleen het moment waarop het werk wordt gedaan, verandert.

Sommige dingen blijven altijd realtime, zodat je ze meteen hoort:

- inserts met een audio-ingang, een hardware-uitgang of een hardware-insert, en inserts die opnemen
- de kanalen die je speelt: de geselecteerde kanalen, de noten van een MIDI-keyboard, alles wat je net speelde
- de Master en alles wat de live delen voeden, zoals sends
- de metronoom en de pluginvensters die live meters tonen

Voor de rest hoor je een wijziging terwijl het speelt iets te laat: een knopbeweging, een faderbeweging, een noot die je in een pattern bewerkt, of het eigen venster van een plugin. Hooguit ongeveer 25 ms. Zolang je aan een knop blijft draaien, krimpt de vertraging tot ongeveer één buffer, en ze groeit een kwartseconde nadat je stopt weer terug.

Stoppen of door de song springen gooit weg wat vooruit is gerenderd. Offline-exports gebruiken nooit render ahead.

Zet het uit als je een bewerking op hetzelfde moment wilt horen bij een grote buffer, of als je iets wilt testen tegen het gewone realtime-pad. Als je project al goed draait bij jouw buffergrootte, zie je geen verschil.

Er is nog geen markering op het scherm die toont wanneer render ahead werkt.

## Als er geen geluid is

- Kijk eerst naar `Status`. Is er geen apparaat open, kies dan een uitvoerapparaat.
- Probeer een andere driver. Op Windows laat `Windows Audio (gedeeld)` andere programma's hun geluid houden, en `DirectSound (verouderd)` is er voor als de andere niet werken.
- Controleer de Master-fader in de [Mixer](/wiki/mixer/) en de knop `MASTER` in de werkbalk.
- In Pattern-modus speelt alleen het huidige pattern. Is het leeg, dan hoor je niets. Druk op `L` voor Song-modus.
- Als het geluid op Linux hapert, laat `Status` zien of de audiothread realtime-prioriteit kreeg. [Probleemoplossing](/wiki/troubleshooting/) bevat de oplossing.

## Als het audioapparaat stopt

Een audio-interface kan midden in een sessie verdwijnen: een USB-kabel gaat eruit, een driver herstart of het systeem verwijdert het apparaat. LYNX SHARE let hierop en laat je niet raden.

Wat er gebeurt:

1. LYNX SHARE toont een melding, `The audio device {name} stopped`, met de naam van het apparaat.
2. Als je aan het opnemen was, stopt de opname en blijft de take bewaard. De melding zegt het: `Recording stopped and the take is kept.` Wat het bestand bereikte voordat het apparaat verdween, staat in de take.
3. Het systeem kan ondertussen naar zijn standaarduitvoer overschakelen. LYNX SHARE ziet dat niet als jouw keuze.
4. Zodra het apparaat weer in de lijst staat, opent LYNX SHARE het opnieuw met de driver, samplefrequentie en buffergrootte die het had. Het probeert het ongeveer elke 2 seconden en geeft na ongeveer 20 seconden op. Een tweede melding zegt `{name} is back: LYNX SHARE uses it again`.

Kies je zelf een ander apparaat in `Opties › Audio-instellingen...` terwijl het eerste weg is, dan blijft die keuze staan. LYNX SHARE schakelt niet uit zichzelf terug.

Als het niet vanzelf opnieuw opent:

- Controleer of het apparaat in `Uitvoerapparaat` staat. Kies het opnieuw en klik op `Een testgeluid afspelen`.
- Probeer de kabel en een andere USB-poort, en daarna `Lijst vernieuwen` op de MIDI-pagina voor MIDI-apparatuur.
- Kies bij een driver die een herstart nodig heeft (bijvoorbeeld na een update) het apparaat opnieuw nadat je de driver of de computer hebt herstart.

MIDI-apparaten volgen hetzelfde idee. Een keyboard dat je later aansluit, verschijnt zonder herstart in de lijst `Invoerapparaten`.

Als LYNX SHARE eindigt terwijl het een apparaat opent, bijvoorbeeld doordat de driver vastloopt, meldt de volgende start dat na het bericht over een onverwacht einde: `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Kies het apparaat opnieuw in `Opties › Audio-instellingen...` wanneer de driver werkt. [Probleemoplossing](/wiki/troubleshooting/) heeft meer.

## Goed om te weten

- ASIO bestaat alleen op Windows.
- Met `Windows Audio (gedeeld)` is de kleinste buffer de mengstap van het systeem. De opmerking onder het vak `Driver` geeft het getal voor jouw apparaat. Gebruik voor lagere latentie de exclusieve modus of een ASIO-driver.
- Met PipeWire loopt de buffer van 32 tot 2048 samples en de samplefrequentie van 44,1 tot 192 kHz. Houdt PipeWire zijn eigen frequentie aan, dan resamplet het de stream van LYNX SHARE.
- Met PipeWire valt LYNX SHARE terug op `System default` als een genoemd apparaat wordt losgekoppeld, en blijft de buffergrootte behouden.
- Als PipeWire het apparaat opent maar LYNX SHARE nooit om audio vraagt, meldt een bericht dat na anderhalve seconde. Dat gebeurt als er geen sessiebeheerder (WirePlumber) draait om de streams te verbinden. Start hem, bijvoorbeeld met `systemctl --user start wireplumber`, of kies ALSA.
- `Status` toont ook de audio-CPU-belasting en telt dropouts (buffer underruns). Is er een ingang open, dan toont het de ingangslatentie en de totale latentie (round trip): de gemeten waarde als `De round trip meten` voor deze opstelling een resultaat heeft, anders de cijfers van de driver.
- Drivers melden vaak minder vertraging dan er echt is. ASIO4ALL met een USB-interface laat ongeveer 4 ms weg, en `Windows Audio (gedeeld)` kan veel meer weglaten. Zonder meting landen takes dan zoveel te laat. Meet de round trip één keer per driver, apparaat, samplerate en buffergrootte met een kabel of loopback van een uitgang naar een ingang. Zonder loopback kan niets hem meten, en worden de cijfers van de driver gebruikt.
- ASIO4ALL onthoudt zijn apparaatkeuze per programma. Blijft LYNX SHARE stil met ASIO4ALL, klik dan op `Driverinstellingen...` en zet daar je interface aan.
- Wil je op een Mac opnemen met het ene apparaat en afspelen via een ander (bijvoorbeeld een USB-microfoon en de ingebouwde luidsprekers), voeg ze dan samen in Audio-MIDI-configuratie: "+" › "Maak samengesteld apparaat aan", vink beide apparaten aan en zet "Driftcorrectie" aan voor het apparaat dat niet de klokbron is. Kies daarna het samengestelde apparaat als `Uitvoerapparaat` en `Invoerapparaat`. Twee losse apparaten houden elk hun eigen klok en lopen bij een lange opname uit elkaar, wat kan klikken.
- Bluetooth-koptelefoons en -luidsprekers voegen een eigen vertraging toe, vaak 100 tot 300 ms, die de driver niet meldt, en veel headsets schakelen naar een modus met lage kwaliteit zolang hun microfoon open is. Neem op en speel live via een bedrade koptelefoon of de uitgang van je audio-interface; om terug te luisteren is Bluetooth prima.
- Je kunt de drivers en apparaten tonen zonder het venster te openen. Zie `--devices` in [Opdrachtregel](/wiki/command-line/).

## Vanuit FL Studio: zijn bufferopties

De audio-instellingen van FL Studio hebben vier bufferschakelaars. LYNX SHARE heeft er geen van, om deze redenen:

| FL Studio | In LYNX SHARE |
|---|---|
| `Mix in buffer switch` (ASIO) | Altijd aan: LYNX SHARE mixt in de buffer switch van de driver |
| `Triple buffer` (ASIO) | Gebruik `Vooruit renderen (minder CPU bij kleine buffers)` (standaard aan) of een grotere buffer. Beide houden klikken weg bij bijna volle CPU-belasting |
| `Use hardware buffer` (Primary Sound Driver) | Windows mixt DirectSound sinds Vista niet meer in hardware |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` en ASIO draaien al in 32-bit float. `DirectSound (verouderd)` blijft op 16 bit |

## Gerelateerd

- [Instellingen](/wiki/settings/)
- [Opnemen](/wiki/recording/)
- [MIDI-controllers](/wiki/midi-controllers/)
- [Probleemoplossing](/wiki/troubleshooting/)
- [Prestatietips](/wiki/performance-tips/)
- [Naar outboard-apparatuur sturen](/wiki/hardware-outputs/)
