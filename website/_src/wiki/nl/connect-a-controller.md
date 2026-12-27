---
source: b10a71b4f9
review: machine-translated, native review due in 0.1.36 (round 193a)
---
Elk MIDI-keyboard en elke padcontroller werkt met LYNX SHARE. Sommige stellen zichzelf in. Bij de andere kost het een paar klikken per knop.

## 1. Zet hem aan

1. Sluit de controller aan en open `Opties › MIDI-instellingen...` (`F10`).
2. Vink hem aan onder `Invoerapparaten`. Staat hij niet in de lijst, klik dan op `Lijst vernieuwen`.
3. Speel een toets. Het kanaal dat in het [Channel Rack](/wiki/channel-rack/) is geselecteerd, klinkt.

Een controller toont vaak twee of meer poorten. De eerste stuurt meestal de toetsen en pads. Een tweede, vaak met `DAW`, `MCU` of `MIDIIN2` in de naam, stuurt de transportknoppen, faders en lampjes. Vink ze allebei aan.

## 2. Kijk of hij zichzelf instelt

Kijk naar `Type controller` naast elke poort.

- De naam van een profiel tussen haakjes: knoppen, faders, draaiknoppen, pads en lampjes zijn ingesteld. Ga naar stap 5.
- `Generieke controller`: je controller speelt noten. Koppel de andere bedieningselementen zoals in stap 3 en 4.

Deze hebben een profiel. De meeste werken via een tweede poort, en sommige hebben een instelling op het apparaat nodig.

| Controller | Wat je eerst doet |
|---|---|
| Arturia MiniLab 3 | Zet de poort `MiniLab 3 MCU` aan |
| Arturia KeyLab Essential mk3 | Zet in het MIDI Control Center van Arturia de DAW-modus op Mackie Control en zet de poort `MCU/HUI` aan |
| Novation Launchkey MK3 | Vink de tweede poort aan (`DAW`) |
| Akai APC Key 25 mk2 | Vink de tweede poort aan |
| Akai Fire | Niets. Wordt hij niet aan zijn naam herkend, kies dan zelf `Akai Fire` |
| Korg nanoKONTROL2 | Start hem in een Mackie Control-modus en kies daarna zelf het type |
| Een andere controller met een Mackie Control-modus | Zet hem in die modus. Wordt hij niet aan de naam herkend, kies dan zelf `Mackie Control Universal` |

De profielen zijn geschreven op basis van de documenten van de makers. Ze zijn nog niet op een echt apparaat geprobeerd, dus [laat ons weten](https://github.com/Ka1-S/LYNX-SHARE/issues) hoe de jouwe werkt.

De Akai MPK mini heeft nog geen profiel. Koppel hem zoals in stap 3 en 4.

## 3. Een draaiknop of fader koppelen

1. Klik in LYNX SHARE met de rechtermuisknop op de draaiknop of fader.
2. Kies `Snelkoppeling: beweeg een knop op de controller (LYNX)`.
3. Beweeg de draaiknop of fader op je controller. Hij is gekoppeld, en de koppeling wordt met het project opgeslagen.

Voor de knoppen van een instrument open je het instrument en doe je hetzelfde bij elke knop.

## 4. Afspelen, stoppen, opnemen en clips koppelen

1. Kies `Opties › MIDI-toewijzingsmodus`. Druk in de [Clipstart-lay-out](/wiki/layouts/) op `Ctrl+M`.
2. Alles wat gekoppeld kan worden, is gekleurd. Klik op afspelen, stoppen of opnemen. In de Clipstart-lay-out kun je ook op een clip, een scene of `Sessie-opname` klikken.
3. Druk op de knop of pad van je controller.
4. Zet `MIDI-toewijzingsmodus` op dezelfde manier uit. De koppelingen werken nu.

Kunnen de transportknoppen van je keyboard MMC (MIDI Machine Control) sturen, kies dat dan op het keyboard, met apparaatnummer 127 (alle) of 0. Afspelen, stoppen en opnemen werken dan zonder iets te koppelen, en terug- en vooruitspoelen gaan een maat verder. Een druk die zowel als MMC als als gekoppelde noot binnenkomt, telt één keer. De schakelaar ervoor is `Afspelen, stoppen en opnemen met MMC-knoppen (LYNX)` in de MIDI-instellingen, standaard aan.

## 5. Clips spelen met de pads

Kies `Beeld › Indeling › Clipstart (Ableton Live)` om het cliprooster te zien. Bij een Akai APC Key 25 mk2, een Akai Fire of een Novation Launchkey MK3 tonen de pads er een deel van. Bij elke andere controller koppel je de pads die je wilt zoals in stap 4.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| De pads van steps op clips zetten | Shift + Play | Device Lock |
| Een clip spelen, of opnemen in een leeg slot van een track die klaarstaat voor opname | De bijbehorende pad | De bijbehorende pad |
| Een scene spelen | Scene Launch, één knop per rij | De knop `>` speelt de bovenste rij |
| Stoppen | Een trackknop, of Stop All Clips | Stop / Solo / Mute stopt alle clips |
| Naar andere tracks en scenes gaan | Shift + trackknoppen 1 tot 4 | De track- en sceneknoppen |

Een verlichte pad bevat een clip. Hij wordt groen terwijl de clip speelt, knippert terwijl de clip op zijn beurt wacht en is rood terwijl hij opneemt.

## 6. Een Akai Fire gebruiken

De vier modusknoppen bepalen wat de 64 pads doen.

| Modus | De pads |
|---|---|
| STEP | Een rij is een kanaal, een pad is een stap. Druk om hem te zetten, druk nog eens om hem weg te halen |
| NOTE | Spelen het gekozen kanaal, als pianotoetsen of met een kwart per rij. Druk op SELECT en draai eraan om dat te wisselen |
| DRUM | Spelen de pads van de FPC, de slices van een slicer of, na SELECT, één pad per kanaal |
| PERFORM | Spelen de clips op het scherm: het clipraster van de clipstart-lay-out, of de Playlist in de performance-modus |

- Draai aan SELECT om door de rijen te gaan. De GRID-knoppen gaan door stappen, octaven of clips.
- Houd de pad van een stap vast en draai aan een knop om die stap te veranderen: velocity, panning, Mod X of Mod Y. SELECT blijft de rijen verplaatsen terwijl je een pad vasthoudt.
- De knop naast de draaiknoppen kiest wat ze regelen: het kanaal, het mixerspoor of het instrument. User 1 zijn de regelaars 1 tot 4 van het instrument, User 2 de regelaars 5 tot 8. Een draaiknop die je zelf hebt gekoppeld, volgt in alle vier jouw koppeling.
- Zonder clips op het scherm blijven de pads van PERFORM donker.

Akai publiceert geen MIDI-indeling van de Fire, dus zijn profiel volgt de [beschrijving van SEGGER](https://blog.segger.com/decoding-the-akai-fire-part-1/). Ook dit is nog niet op een echt apparaat geprobeerd. Het kleine scherm wordt voorlopig niet gebruikt.

## Als er niets gebeurt

- In Windows kan vaak maar één programma tegelijk een controller gebruiken. Sluit andere muziekprogramma's en de app van de maker en klik dan op `Lijst vernieuwen`.
- De lampjes blijven uit: lees de regel naast `Type controller`. Die noemt de poort waar de lampjes naartoe gestuurd worden.
- Een draaiknop of fader van een profiel doet eerst niets: hij neemt het over zodra hij de waarde op het scherm bereikt, zodat er niets verspringt. Een knop die je zelf hebt gekoppeld, verandert de waarde meteen. Zet `Pickup (takeover-modus)` aan in de MIDI-instellingen om die ook te laten wachten.

Werkt er iets niet bij die van jou? [Laat het ons weten](https://github.com/Ka1-S/LYNX-SHARE/issues).

## Gerelateerd

- [MIDI-controllers](/wiki/midi-controllers/)
- [Lay-outs](/wiki/layouts/)
- [Opnemen](/wiki/recording/)
- [Een hardware-synth bespelen](/wiki/hardware-synth/)
