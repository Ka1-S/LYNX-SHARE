---
source: 0bccef2fdb
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Een `MIDI Out`-kanaal maakt zelf geen geluid. Het stuurt MIDI naar een keyboard, synthmodule of drumcomputer die je op de computer aansluit. LYNX SHARE stuurt de noten op het moment dat je ze zou horen, zodat de hardware gelijk blijft lopen met de rest van de song.

## Instellen

1. Sluit de synth aan. Open `Opties › MIDI-instellingen...` (`F10`). Onder `Uitvoerapparaten` hoort je apparaat te staan. Staat het er niet, klik dan op `Lijst vernieuwen`. De pagina zegt `Geen MIDI-uitvoerapparaten gevonden.` als er niets is aangesloten.
2. Geef het apparaat een `Poort`-nummer, bijvoorbeeld 1. Het nummer is alleen een naam die kanalen aan apparaten koppelt.
3. Klik in het [Channel Rack](/wiki/channel-rack/) op het vak `+ kanaal toevoegen` en voeg `MIDI Out` toe. Het staat in het instrumentmenu onder `MIDI`.
4. Open het kanaal. Zet zijn `Poort` op hetzelfde nummer en kies het MIDI-kanaal waarop je synth luistert (1 tot 16).
5. Schrijf noten voor het kanaal in de [Piano Roll](/wiki/piano-roll/), of speel het. De synth speelt ze.

Een poort kan meerdere apparaten hebben, en een apparaat kan door meerdere kanalen worden bespeeld. Plugins waarvan de MIDI-ingangspoort hetzelfde nummer heeft, spelen het kanaal ook.

## Wat het kanaal verstuurt

Het venster toont 72 regelaars op 8 pagina's, 9 knoppen per pagina.

| Onderdeel | Wat het doet |
|---|---|
| Noten | Note on en note off. `Notenkleur aan MIDI-kanaal koppelen` stuurt elke noot op het kanaal van zijn kleur |
| Patch en `Bank MSB / LSB` | Program change, eventueel met eerst een bankselectie |
| Regelaars | Elke knop stuurt een controller (CC), RPN, NRPN, channel aftertouch of een noot. Klik met rechts op een knop en kies `Instellen...` om zijn `Type`, `Controller`, `Bereik` en `Kanaal overschrijven` in te stellen |
| `Pan, volume en toonhoogte verzenden` | De eigen pan, het volume en de pitch van het kanaal gaan eruit als CC 10, CC 7 en pitch bend |
| `Reset` | Stuurt all controllers off (CC 121) en de rest van de reset |
| `Alle regelaarwaarden nu verzenden` | In het menu `Opties`. Stuurt de waarde van elke actieve regelaar opnieuw |

Knoppen bewegen mee met automatiseringsclips en patternevents, zoals elke andere knop. `Presets` laadt en bewaart een set regelaars als FL Studio-preset in `.fst`. Je eigen presets staan onder `Mijn presets`.

## Timing

LYNX SHARE rekent uit wanneer je elke noot zou horen: het begin van het blok, plus de buffer, plus de uitgangslatentie van het audioapparaat, plus de vertraging van de plugins ervoor. Op dat moment stuurt het het bericht. Als het geluid van je synth ook via het audioapparaat wordt gespeeld, blijven die twee samen.

Noten die worden vastgehouden als je stopt met afspelen, worden beëindigd, zodat er niets blijft hangen.

## Wat nog niet werkt

- SysEx-berichten worden niet naar hardwarepoorten gestuurd.
- Op Linux kan een bericht een paar milliseconden te laat vertrekken. Het is betrouwbaarder met realtimeprioriteit, zoals in [Audio instellen](/wiki/audio-setup/).
- Er is geen gecombineerd instrument dat MIDI naar een synth stuurt en de audio ervan met vertragingscompensatie terugbrengt. Sluit de audio van de synth aan op een ingang en gebruik hem op een Mixer-insert, of gebruik een [Hardware Insert](/wiki/hardware-outputs/).
- Het pad is getest zonder echte poort, met een stand-in. Meld het als het met jouw apparaat mislukt.

Om ook de klok van de synth te synchroniseren, zie [Synchroniseren met hardware](/wiki/sync-with-hardware/).

## Gerelateerd

- [Synchroniseren met hardware](/wiki/sync-with-hardware/)
- [MIDI-controllers](/wiki/midi-controllers/)
- [Channel Rack](/wiki/channel-rack/)
- [Naar externe apparatuur sturen](/wiki/hardware-outputs/)
