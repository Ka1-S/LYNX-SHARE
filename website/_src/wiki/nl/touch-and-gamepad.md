---
source: cf4365cd92
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Twee extra's van LYNX SHARE maken de app bespeelbaar zonder muis en toetsenbord. Beide staan uit totdat je ze aanzet, en je kunt ze zonder nadeel negeren.

## Touchscreen

De Touch-modus is gemaakt voor laptops en tablets met een touchscreen. Een muis blijft werken zoals eerst.

1. Als LYNX SHARE voor het eerst een vinger ziet, biedt het `Aanraakmodus aanzetten` aan. Je kunt ook `Beeld › Aanraakmodus` in de Eenvoudige lay-out gebruiken, of de schakelaar in `Opties › LYNX-extra's...`.
2. Gebruik je vingers.

| Gebaar | Wat het doet |
|---|---|
| Tikken | Een klik |
| Slepen | Een muissleep. De vinger mag tot ongeveer 10 pixels bewegen en telt nog steeds als een tik |
| Lang indrukken (ongeveer een halve seconde) | Een rechtsklik op die plek: het menu van wat onder je vinger zit. Werkt in elke lay-out |
| Lang indrukken op een knop | Opent een waardepop-up met de knoppen `-` en `+` |
| Twee vingers die samen bewegen | Scrolt de tijdlijn en de editor |
| Knijpen | Zoomt de tijdlijn en de editor |

In de [Eenvoudige lay-out](/wiki/simple-layout/) maakt de Touch-modus ook de bedieningselementen vingergroot (hetzelfde als `Grote bedieningselementen (aanraakformaat)` in het menu `Beeld`). Het scrollen met twee vingers en het knijpen werken alleen in de Eenvoudige lay-out. In de andere lay-outs heb je tikken, slepen en lang indrukken.

Om noten met een vinger te spelen, zie het touchtoetsenbord in [MIDI-controllers](/wiki/midi-controllers/).

## Gamecontroller

Een gamecontroller bedient het transport en kan aan elke regelaar worden gekoppeld. Het werkt op Windows en Linux met controllers in Xbox-stijl. Op macOS toont het aanvinken `Gamecontrollers worden op dit systeem nog niet ondersteund. Gebruik in plaats daarvan een MIDI-controller.`

1. Sluit de controller aan.
2. Open `Opties › MIDI-instellingen...` (`F10`) en vink `Een gamecontroller gebruiken` aan.
3. LYNX SHARE toont `Gamecontroller verbonden`. Het toont `Gamecontroller losgekoppeld` als je hem eruit trekt.

### De standaardindeling

| Bediening | Wat het doet |
|---|---|
| `A` | Afspelen / stoppen |
| `B` | Opnemen |
| `X` | Ongedaan maken |
| `Y` | Metronoom |
| D-pad omhoog / omlaag | Vorige track / volgende track |
| D-pad links / rechts | Een maat terug / een maat vooruit |
| `LB` / `RB` | Vorig pattern / volgend pattern |
| `Begin` | Het exportvenster |
| `Terug` (ingedrukt houden) | Toont een afbeelding van de hele indeling |
| `LT` / `RT` | Volume van de geselecteerde track omlaag / omhoog zolang je ingedrukt houdt, 12 dB per seconde bij volledig indrukken |
| Linkerstick, links en rechts | De pan van de geselecteerde track |
| Rechterstick | Vrij: koppel hem aan een willekeurige knop |

### Een knop of stick aan een regelaar koppelen

Elke knop en stick stuurt ook een MIDI-controller op kanaal 16. Knoppen sturen 127 bij indrukken en 0 bij loslaten. De sticks en triggers sturen 0 tot 127, met de sticks gecentreerd op 64.

1. Klik met rechts op een knop en kies `Snelkoppeling: beweeg een knop op de controller (LYNX)`.
2. Beweeg de stick of druk op de knop van de controller.

De koppeling werkt als elke andere [MIDI-controllerkoppeling](/wiki/midi-controllers/). De gebruikte controllers zijn 102 tot 115 voor de 14 knoppen, 20 en 21 voor de triggers en 116 tot 119 voor de stickassen.

## Gerelateerd

- [Eenvoudige lay-out](/wiki/simple-layout/)
- [MIDI-controllers](/wiki/midi-controllers/)
- [Instellingen](/wiki/settings/)
