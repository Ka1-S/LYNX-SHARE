---
source: 5a97182144
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Het onderste deel van het Pluginbeheer, met de opmerking dat elk pluginbestand in een apart proces wordt onderzocht](/assets/img/wiki/plugin-manager-scan.webp)

LYNX SHARE host instrument- en effectplugins van andere makers. Het vindt ze door de pluginmappen te scannen, en `Opties › Pluginbeheer...` toont wat het heeft gevonden. De eigen instrumenten en effecten van LYNX SHARE staan beschreven in [Ingebouwde instrumenten en effecten](/wiki/built-in/).

## Een plugin scannen en toevoegen

1. Kies `Opties › Plugins scannen`. De voortgang staat in de hintbalk en je kunt gewoon doorwerken.
2. Staat de plugin in een eigen map, open dan `Opties › Pluginbeheer...`, klik op `Pluginmappen...`, voeg de map toe en klik op `Nieuwe plugins zoeken`.
3. Druk op `F8` voor de pluginkiezer en typ een deel van de naam van de plugin.
4. Dubbelklik erop of druk op `Enter`. Een instrument wordt een nieuw kanaal. Een effect komt in de geselecteerde Mixer-insert.

Bij de eerste start scant LYNX SHARE de pluginmappen op de achtergrond terwijl de welkomstkaart open is. `Opties › Installatiewizard (taal, audio, pluginmappen)...` toont de mappen opnieuw. LYNX SHARE zoekt ook een paar seconden na elke start naar nieuwe plugins.

## Formaten per systeem

| Systeem | Gehoste formaten |
|---|---|
| Windows | VST3, CLAP, VST2, JSFX |
| macOS | VST3, CLAP, Audio Units, JSFX |
| Linux | VST3, CLAP, LV2, VST2, JSFX |

VST2 wordt op macOS niet gehost. Op Linux werken Windows-plugins via [yabridge](https://github.com/robbert-vdh/yabridge) en Wine, die je zelf installeert: voeg de map waarmee yabridge synchroniseert toe als pluginmap.

JSFX-scripts, het effect- en instrumentformaat van REAPER, draaien op elk systeem: LYNX SHARE levert 31 gratis scripts mee (van chokehold, MIT-licentie), in de Browser onder `Plugindatabase › Effecten › JSFX` en `Plugindatabase › Generators › JSFX` en in de pluginkiezer. Scripts in `Documents/LYNX/JSFX` en in de Effects-map van REAPER worden ook gevonden, en `Instellingen › Bestanden › JSFX-mappen` voegt meer mappen toe. LYNX SHARE toont de sliders van een script in een eigen paneel. De sectie `@gfx`, het deel van een script dat zijn eigen beeld tekent (meters, curves, toetsenborden), wordt niet getekend: zo'n script speelt nog steeds, maar je stelt het alleen in via zijn sliders.

## Het Pluginbeheer

| Regelaar | Wat het doet |
|---|---|
| Zoekvak | Filtert op naam, fabrikant, formaat of bestand |
| `Alle`, `Instrumenten`, `Effecten`, `Favorieten`, `Mislukt` | Kiezen welke plugins worden getoond |
| Sterkolom | Markeert een favoriet |
| Kolom `Bits` | 32, 64 of 32+64 (Windows) |
| Kolom `Status` | `OK`, `Niet gevonden` of `Laden mislukt` |
| `Nieuwe plugins zoeken` | Scant naar bestanden die nog niet in de lijst staan |
| `Herscannen...` | Vergeet de mislukte bestanden en onderzoekt elk bestand opnieuw |
| `Pluginmappen...` | Bewerkt de mappen die worden gescand |
| `Pluginbestand toevoegen...` | Voegt één pluginbestand toe |

Elk pluginbestand wordt in een apart proces onderzocht. Een bestand dat crasht of 30 seconden vastloopt, wordt als mislukt gemarkeerd en later overgeslagen. Op Windows staan de mislukte bestanden met de reden in `%APPDATA%\LYNX\scan-failures.log`.

De standaardmappen worden gescand, plus die je zelf toevoegt:

- Windows: `Common Files\VST3`, `Common Files\CLAP`, `Common Files\VST2`, `VSTPlugins` en `Steinberg\VSTPlugins` onder Program Files, en de mappen die FL Studio gebruikt als het is geïnstalleerd.
- macOS: `VST3`, `Components` en `CLAP` in `~/Library/Audio/Plug-Ins` en `/Library/Audio/Plug-Ins`.
- Linux: `~/.vst3`, `~/.clap`, `~/.lv2`, `~/.vst` en dezelfde mappen onder `/usr/lib` en `/usr/local/lib`.

## Vastgemaakte en losgemaakte pluginvensters

De editor van een plugin opent in het hoofdvenster, net als de andere panelen. Met `Losgemaakt` in het menu van het pluginvenster krijgt die plugin een eigen venster, en met `Altijd bovenop` in hetzelfde menu blijft een losgemaakt venster boven de andere vensters van LYNX SHARE.

Met `Alle nieuwe plug-ins losmaken` in `Opties › Algemene instellingen...` opent elke plugin die je toevoegt losgemaakt. Met `Extra › Alle plugin-editors omschakelen naar` stel je `Vastgemaakt` of `Losgemaakt` in voor alle plugins van het project.

## Plugins in een apart proces draaien

Standaard draait een plugin binnen LYNX SHARE, dus een plugin die crasht kan het programma meetrekken. Als optie draait elke plugin in een eigen proces.

1. Open `Opties › Algemene instellingen...`.
2. Zet `Plugins in een apart proces draaien (beschermt LYNX SHARE tegen crashes)` aan.
3. Open het project opnieuw om het toe te passen op plugins die al open zijn.

Als zo'n plugin crasht of niet meer reageert, wordt hij gemute, verschijnt er een melding en blijft LYNX SHARE draaien. Met `Herladen` in die melding start de plugin opnieuw met de instellingen van de laatste save of back-up, zonder het project opnieuw te openen. De editor van de plugin opent in een eigen venster en kan niet worden vastgemaakt of vastgezet.

Om dit voor één plugin te doen, gebruik je `In een apart proces draaien` of `<plugin> altijd in een apart proces draaien` in het wrappermenu van het pluginvenster. Als de editor van een plugin crasht, biedt de melding die verschijnt ook de tweede aan.

Dit werkt op Windows en Linux, en sinds 0.1.25 op macOS.

Een plugin die binnen LYNX SHARE crasht, wordt uitgeschakeld, en ook in zijn melding staat `Herladen`. Later gebruik je `Gecrashte plugin herladen` in het menu van het kanaal of van het effectslot.

## 32-bit plugins (alleen Windows)

Op Windows draaien 32-bit VST2- en VST3-plugins via een brug (`LYNX-bridge32.exe`). De brug voegt geen latency toe. De kosten per blok zijn klein: op een test-pc ongeveer 0,02 tot 0,03 ms meer per blok van 256 samples dan in het eigen proces van LYNX SHARE, evenveel als een 64-bit plugin in een apart proces. Een plugin die daarin crasht, stopt op zichzelf terwijl LYNX SHARE blijft afspelen. De editor van een plugin in de brug opent in een eigen venster en kan niet worden vastgemaakt of vastgezet. Als zowel een 32-bit- als een 64-bit-build van een plugin is geïnstalleerd, kiest `Bitgrootte` in `Wrapper-instellingen` van het pluginvenster welke wordt geladen.

## Prestatiemonitor voor plugins

![De prestatiemonitor voor plugins: één rij per instrument en effect met zijn aandeel in de verwerkingstijd](/assets/img/wiki/plugin-monitor.webp)

`Extra › Prestatiemonitor voor plugins...` toont elk instrument en effect met de verwerkingstijd die het kost: nu, gemiddeld en op zijn piek. 100% betekent één processorkern die de hele duur van de audio bezig is.

| Instelling | Wat het doet |
|---|---|
| `Zoeken` | Filtert op plugin, kanaal of insert |
| `Alleen plugins` | Verbergt de eigen instrumenten en effecten van LYNX SHARE |
| `Bevriezen` | Stopt het bijwerken van de getallen |
| `Resetten bij afspelen` | Begint gemiddelden en pieken opnieuw bij elke start van het afspelen |
| `Reset` | Wist gemiddelden en pieken nu |

## De uitgangen van een instrument naar aparte inserts sturen

Een instrumentplugin met meerdere uitgangen kan elke uitgang op een eigen Mixer-insert laten spelen. Klik in het venster van de plugin op `Wrapper-instellingen` en dan op het tabblad `Verwerking`. Onder `Verbindingen` heeft elke uitgang een lampje dat hem aan of uit zet en een getal: op hoeveel inserts na de eigen insert van het kanaal hij speelt. `Uitgangen automatisch toewijzen` geeft elke uitgang de volgende insert, en met `Reset` ga je terug naar de standaardwaarden.

## De eigen plugins van FL Studio

De eigen plugins van FL Studio, zoals Sytrus, Harmor en Patcher, werken alleen binnen FL Studio. Om ze in LYNX SHARE te gebruiken, gebruik je de pluginversie van FL Studio die erbij zit. Op Windows wordt die geïnstalleerd als `FL Studio VSTi` en `FL Studio VSTi (Multi)` in `C:\Program Files\Common Files\VST2`. Op macOS is het een Audio Unit.

1. Scan naar plugins. Beide verschijnen als instrumenten met de leverancier Image-Line. De eerste scan kan even duren, omdat heel FL Studio binnen de plugin start.
2. Voeg `FL Studio VSTi` toe aan een kanaal en open zijn venster. Klik op het FL Studio-logo om het eigen venster van FL Studio te openen, met zijn Channel rack, Mixer en browser.
3. Voeg in het Channel rack van FL Studio een instrument toe. Een nieuwe FL Studio-plugin begint met één lege Sampler en maakt geen geluid tot je er een toevoegt. Noten van LYNX SHARE spelen het kanaal dat in het Channel rack van FL Studio is geselecteerd.
4. De eigen patterns van FL Studio spelen mee als LYNX SHARE speelt, op het tempo van LYNX SHARE.

Wat je binnen FL Studio bouwt, wordt met het LYNX SHARE-project opgeslagen. `FL Studio VSTi (Multi)` heeft 16 stereo-uitgangen, die op aparte inserts kunnen spelen (zie de sectie hierboven). Je FL Studio-licentie bepaalt welke FL-plugins erin werken. LYNX SHARE laadt de pluginbestanden van FL Studio niet zelf.

Als de FL Studio-plugin als `Laden mislukt` wordt vermeld, klik dan met de rechtermuisknop erop in `Opties › Pluginbeheer...` en kies `Opnieuw proberen (dit bestand nu scannen)`.

## De eigen plugins van LYNX in andere DAW's

De eigen effecten en instrumenten van LYNX SHARE, zoals Facet EQ, Apex Limiter, LYNX Tune en LYNX Model, zijn er ook als plugins voor andere DAW's. Ze zijn een aparte, optionele download op de [releasepagina](https://github.com/Ka1-S/LYNX-SHARE/releases): `LYNX-Plugins-<version>` voor Windows, macOS en Linux.

- Alle plugins zitten in één CLAP-bestand, `LYNX Plugins.clap`. Een korte lijst is er ook als VST3 en, op Linux, als LV2.
- Instrumenten in het pakket: LYNX FM10, LYNX Model, LYNX Fourfold, LYNX Wavecoil en LYNX Duoloom.
- Neem op Windows `LYNX-Plugins-<version>-win-x64.7z` (ongeveer 20 MB). De `.zip` (ongeveer 190 MB) bevat dezelfde bestanden.
- Start het installatiescript in het archief (`install.cmd` op Windows, `install.sh` op macOS en Linux) en laat je DAW de plugins opnieuw scannen.
- Een plugin opent dezelfde editor als in LYNX SHARE, en zijn status opent in LYNX SHARE als project.

De volledige lijst staat in [PLUGINS-PACK.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/PLUGINS-PACK.md).

## De map Plugin database

De mappen van de Plugin database in de [Browser](/wiki/browser/), de pluginkiezer en de pluginmenu's zijn een map op schijf: `LYNX/Plugin database` in je map Documenten. Om hem te openen klik je met rechts op `Plugindatabase` in de Browser en kies je `Openen`.

- `Effecten` en `Generators` bevatten één `.lynxplugin`-bestand per plugin. Maak mappen en submappen (tot 4 niveaus) en verplaats de bestanden erin.
- Hernoem een bestand om de plugin in de menu's te hernoemen. Verwijder een bestand om de plugin uit de menu's te halen. Hij wordt niet gedeïnstalleerd.
- `Geïnstalleerd` heeft een item voor elke plugin. Kopieer er een naar `Effecten` of `Generators` om een plugin terug te halen.

## Een project openen zonder zijn plugins

`Bestand › Openen zonder plugins van derden...` opent een LYNX SHARE-project met alle plugins van derden uitgeschakeld, voor een project dat niet wil openen of crasht tijdens het laden. De opgeslagen instellingen van de plugins blijven bewaard. `Bestand › Plugins weer inschakelen...` zet ze weer aan.

## Als een plugin niet is geïnstalleerd

LYNX SHARE zoekt dezelfde plugin eerst op identificatie, dan op bestand, dan op naam. Een project dat met de VST2 is opgeslagen, opent met de VST3 van hetzelfde product en andersom, maar dan speelt de plugin met zijn standaardinstellingen.

Is een effect helemaal niet geïnstalleerd, dan neemt een LYNX SHARE-effect met dezelfde rol zijn slot over en blijft het origineel in het project. Waar de opgeslagen instellingen van de plugin te lezen zijn, begint de vervanger met overeenkomstige instellingen. De schakelaar is `Ontbrekende plugins vervangen door LYNX-SHARE-equivalenten` in `Opties › Algemene instellingen...`. Zie [Ingebouwde instrumenten en effecten](/wiki/built-in/). `Help › Ontbrekende bestanden...` toont de plugins die zijn vervangen.

## Goed om te weten

- Het venster van een gehoste plugin heeft een presetbalk: de eigen programma's van de plugin, je presets, `Preset opslaan...`, `Presetbestand laden...` en `Presetbestand exporteren...`. `.fxp`-, `.fxb`- en `.vstpreset`-bestanden laden alleen in een plugin die binnen LYNX SHARE draait, niet in een apart proces.
- De monitor meet alleen zolang zijn venster open is.
- Zolang het venster van een plugin focus heeft, speelt een toets die de plugin niet gebruikt het toetsenbordpiano. Op Windows, met de toetsenbordknop in de kop van het venster uit, verwerkt LYNX SHARE toetsen vóór de plugin, sneltoetsen inbegrepen.
- Het eigen parametermenu van een VST3-plugin begint met items van LYNX SHARE, zoals `Automation clip maken`. Zie [Automatisering](/wiki/automation/).
- `MPE` onder `MIDI` in de `Wrapper-instellingen` van een plugin stuurt elke noot op een eigen MIDI-kanaal. Zie [MIDI-controllers](/wiki/midi-controllers/).
- Ontbrekende instrumenten worden nog niet vervangen. Een ontbrekende instrumentplugin wordt een ingebouwde synth, gekozen op de naam van het kanaal.

## Gerelateerd

- [Ingebouwde instrumenten en effecten](/wiki/built-in/)
- [Browser](/wiki/browser/)
- [Mixer](/wiki/mixer/)
- [Probleemoplossing](/wiki/troubleshooting/)
