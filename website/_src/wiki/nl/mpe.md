---
source: 47827f9132
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
MPE (MIDI Polyphonic Expression) laat elke noot zijn eigen bend, slide en druk hebben, zoals een Seaboard, een Linnstrument of Push 3 speelt. Het is een toevoeging van LYNX SHARE: FL Studio heeft geen MPE-schakelaar. LYNX SHARE koppelt MPE aan de notenegenschappen die de Piano Roll al heeft.

## Wat elk gebaar wordt

| Op de controller | MIDI-bericht | Eigenschap van de noot | Waar je het ziet |
|---|---|---|---|
| De vinger zijwaarts schuiven of de toets buigen | Pitch bend op het eigen kanaal van de noot | `Fijne pitch`, in cents | Het baanvak van de Piano Roll: `Fijne pitch` |
| De vinger omhoog en omlaag schuiven (slide, timbre) | CC 74 | `Mod X` | Het baanvak: `Mod X` |
| Harder drukken na de aanraking | Channel pressure | `Mod Y` | Het baanvak: `Mod Y` |

De schalen:

- Pitch bend: het bendbereik van het ledenkanaal is 48 halve tonen, de standaard van de MPE-specificatie. De fine pitch bevat -120 tot +120 cent, dus een brede bend wordt afgekapt bij 1,2 halve toon.
- CC 74: het midden (64) is `Mod X` 0,5, het centrum. Lagere waarden gaan omlaag richting 0, hogere omhoog richting 1.
- Druk: geen druk is `Mod Y` 0,5, volle druk is 1. `Mod Y` onder 0,5 stuurt geen druk.

## Zet het aan

1. Open `Opties › MIDI-instellingen...` (`F10`).
2. Zoek het apparaat. Kies in de eerste lijst, waar `Elk MIDI-kanaal` staat, `MPE-controller` (aan het eind van de lijst).
3. Kies in het vak ernaast de ledenkanalen, van `Kanaal 2` tot `Channels 2-16`. De lagere MPE-zone gebruikt MIDI-kanaal 1 als masterkanaal en de kanalen vanaf 2 voor telkens één noot.
4. Speel. Selecteer in het [Channel Rack](/wiki/channel-rack/) een kanaal met een instrument dat de waarden volgt.

De Sampler en de ingebouwde synth van LYNX SHARE volgen fine pitch, `Mod X` en `Mod Y`. Een plugin van derden krijgt MPE wanneer `MPE` aan staat onder `MIDI` in de `Wrapper-instellingen` van het pluginvenster. Elke noot gaat dan uit op een eigen MIDI-kanaal, van 2 tot 16, met de fine pitch als pitch bend van dat kanaal, `Mod X` als CC 74 en `Mod Y` als druk. Plugins die VST3-stemming per noot lezen, krijgen de pitch op die manier.

## Opnemen en bewerken

Opgenomen noten bewaren één waarde van elk van de drie per noot. Ze verschijnen als gewone noten in de [Piano Roll](/wiki/piano-roll/), en het baanvak bewerkt ze.

In de clipweergave van de Clipstart-lay-out toont het tabblad `MPE` de curves van elke noot. Live-sets met expressie per noot openen met hun curves. Het tabblad heeft banen voor `Slide`, `Druk`, `Velocity` en `Release-velocity`, te kiezen in het menu `Baan tonen:`. Klik in een baan op de lijn om een punt toe te voegen, sleep een punt om het te verplaatsen en dubbelklik erop om het te verwijderen. `B` is de tekenmodus: sleep om de curve te tekenen. De curves omvatten pitch bend, slide en druk.

## Beperkingen

- Alleen de lagere zone wordt ondersteund.
- MPE gaat alleen naar fine pitch, `Mod X` en `Mod Y`. Het is geen algemene modulatieroutering per stem.
- Het is niet vergeleken met een opgenomen referentie uit een ander programma, en ook niet met een echte MPE-controller geprobeerd in de eigen tests van LYNX SHARE.

## Gerelateerd

- [MIDI-controllers](/wiki/midi-controllers/)
- [Piano Roll](/wiki/piano-roll/)
- [Lay-outs](/wiki/layouts/)
