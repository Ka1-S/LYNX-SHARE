---
source: 034d49993c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
De meter `CPU` in de werkbalk toont hoeveel van één processorkern de audio gebruikt. 100 % betekent dat één kern de hele duur van de audio bezig is. Als hij bijna vol zit, gaat het geluid knetteren. De stappen hieronder gaan van de snelste naar de grootste.

## 1. Zoek uit wat zwaar is

1. Open `Extra › Prestatiemonitor voor plugins...` (dubbelklikken op de meter `CPU` opent hem ook).
2. Speel het nummer af. Elke plugin of ingebouwd effect is een rij, met `Nu`, `Gem.`, `Piek`, `Langste` en `Pieken`.
3. Klik op een kolom om te sorteren. `Alleen plugins` verbergt de eigen instrumenten en effecten van LYNX SHARE. `Bevriezen` stopt de getallen zodat je ze kunt lezen, en `Resetten bij afspelen` begint de gemiddelden opnieuw elke keer dat je op afspelen drukt.
4. Kijk naar `Langste` en `Pieken`. Een plugin waarvan één enkele aanroep bijna de helft van de bufferduur kost, is degene die het geluid laat haperen, ook als zijn gemiddelde laag is.

Als het geluid wegvalt, noemt de hint ook het traagste kanaal of effect in dat blok. Zie [Probleemoplossing](/wiki/troubleshooting/).

## 2. Smart disable

Een effect of instrument met Smart disable wordt niet aangeroepen zolang het niets te spelen heeft, dus het kost bijna niets als het stil is. Het staat standaard aan.

- In `Opties › Audio-instellingen...` heeft de sectie `CPU` de optie `Smart disable`. Als je die uitzet, wordt elk effect de hele tijd verwerkt, wat zijn eigen schakelaar ook zegt.
- `Smart disable voor nieuwe instrumentplugins` geeft elk nieuw instrumentkanaal de schakelaar. Een plugin wordt dan niet aangeroepen zolang hij geen noten krijgt en zijn geluid 4 seconden stil is geweest.
- Het menu van het effectslot en het menu van het pluginvenster hebben `Smart disable` voor één plugin.
- `Extra › Macro's › Smart disable voor alle plugins omschakelen` zet het in één keer voor alle plugins aan. LYNX SHARE toont een tip met dit item als het bij veel effecten uit staat.

Een plugin met een lange staart, zoals een reverb, blijft spelen totdat zijn staart stil is. Een plugin die zelf geluid maakt (een instrument zonder noten, een ruisgenerator) moet het niet aan hebben.

## 3. Zware effecten

De meeste eigen effecten van LYNX SHARE kosten weinig. Een paar zijn veel zwaarder dan de rest, vooral degene die veel modelleren of op het hele spectrum werken: bijvoorbeeld `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism` en de lange reverbs. Ook verschillende instrumenten, zoals `Kepler`, `Morphine` en `Ogun`, zijn zwaar.

- Gebruik zo'n effect op een bus in plaats van op elk kanaal.
- Zet de kwaliteit of de oversampling van een zwaar effect lager terwijl je schrijft en hoger voor de export.
- `Resamplingkwaliteit` in `Opties › Audio-instellingen...` kost meer bij 64 punten en hoger. Een export gebruikt altijd 32-punts sinc.
- Bevries een zwaar kanaal: klik er met rechts op in het Channel rack en kies `Bevriezen`. Zie [Channel rack](/wiki/channel-rack/).

## 4. Buffergrootte

In `Opties › Audio-instellingen...` geeft een grotere `Buffergrootte` de CPU meer ruimte en minder geknetter, en een kleinere reageert sneller als je op een keyboard speelt. Verhoog hem terwijl je mixt en verlaag hem terwijl je opneemt. Zie [Audio instellen](/wiki/audio-setup/).

## 5. Render ahead

`Vooruit renderen (minder CPU bij kleine buffers)` staat in de sectie `CPU` van `Opties › Audio-instellingen...`. Het staat standaard aan. Tracks die niemand live speelt, worden op een andere thread een stukje vooruit gerenderd, zodat een zwaar project een kleine buffer aankan. De ingangen, de kanalen die je speelt en alles wat ze voeden blijven realtime. Een bewerking op een van de andere tracks is tot ongeveer 25 ms te laat te horen. Als dat je stoort, zet het uit.

`Multithreaded verwerking van generatoren` en `Multithreaded verwerking van de mixer` staan in dezelfde sectie. Ze kunnen de CPU-prestaties verhogen op een computer met meerdere kernen.

## Hoe groot is het verschil?

Op de computer van de auteur spelen de demoprojecten Thief en Exoplanet van FL Studio zelf met LYNX SHARE af met ongeveer 0,4 keer de CPU die ze in FL Studio gebruiken. Een Live-set met zware reverbs speelt af met ongeveer 0,6 keer zijn CPU in Live. Dit zijn metingen op één computer, geen belofte, en je plugins bepalen de rest.

## Gerelateerd

- [Stel je audio in](/learn/audio-setup/)
- [Probleemoplossing](/wiki/troubleshooting/)
- [Channel rack](/wiki/channel-rack/)
