---
source: 133cd474e0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Sync houdt twee apparaten op hetzelfde tempo en op dezelfde plek in de song. LYNX SHARE kan de leider zijn (het stuurt) of de volger (het ontvangt een klok). Beide staan op de MIDI-pagina: `Opties › MIDI-instellingen...` of `F10`.

## Leider zijn: sync versturen

1. Zoek je apparaat onder `Uitvoerapparaten`. Klik op `Lijst vernieuwen` als het ontbreekt.
2. Vink `Master-sync versturen` aan.
3. Kies in het vak ernaast wat je verstuurt:

| Keuze | Wat het verstuurt |
|---|---|
| `MIDI clock` | 24 pulsen per kwartnoot, met Start, Continue, Stop en Song Position Pointer. Het best voor drumcomputers, sequencers en modulaire apparatuur |
| `MTC 24 fps`, `MTC 25 fps` | MIDI Time Code met film- of PAL-snelheid |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop)` | MTC met 30 beelden per seconde |
| `MTC 29.97 fps (non-drop)`, `MTC 29.97 fps (drop)` | MTC met de NTSC-snelheid |

MTC verstuurt de tijd van de song als quarter frames, plus een volledig frame als de positie springt. Gebruik het met recorders in tapestijl en videosoftware. Gebruik `MIDI clock` voor alles wat op een tempo werkt.

4. Druk op afspelen. Het andere apparaat start met LYNX SHARE.

`Offset (ms)` verschuift de sync van -1000 tot 1000 ms. Een positieve waarde verstuurt hem later, een negatieve eerder. Gebruik het als de apparatuur achterloopt. Elke uitgang heeft zijn eigen offset.

`All notes off versturen` stuurt een all-notes-off-bericht naar het apparaat als LYNX SHARE start en na een export. Als je naar een nieuwe plek springt met `Plug-ins resetten bij transport` aan, stuurt het ook all notes off op elk MIDI-kanaal (CC 123), zodat er geen noot blijft hangen.

## Volger zijn: externe klok

Kies onder `Externe sync` een ingang in `Sync met externe clock`. De ingang wordt voor je aangezet onder `Invoerapparaten`.

LYNX SHARE volgt dan het tempo, Start, Continue, Stop en Song Position Pointer van de klok. Het middelt het tempo over een paar tellen, zodat het niet bij elke kleine timingschommeling springt, en het negeert wijzigingen onder 0,1 BPM. Als het van de tel afdrijft, trekt het bij met een kleine snelheidswijziging. Bij een groot verschil springt het naar de juiste plek.

`Offset van de externe sync (milliseconden)` speelt LYNX SHARE later bij een positieve waarde en eerder bij een negatieve. De regel eronder toont de status: `Geen clock`, `Gereed, geen clock`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM` of `Clock is te snel!`.

## Goed om te weten

- LYNX SHARE volgt op dezelfde ingang ook MIDI Time Code als er geen MIDI clock binnenkomt: het start op de positie van de timecode, speelt in het eigen tempo van het project (MTC heeft geen tempo), blijft binnen twee frames ervan en stopt als de timecode stopt. De regel eronder toont dan `Volgt MIDI Time Code` en de positie.
- Een tempo dat door de klok wordt bepaald, past audioclips niet aan. Stel het uiteindelijke tempo in het project in als de audio moet passen.
- Je kunt sync versturen en ook noten naar een hardwaresynth spelen. Zie [Een hardwaresynth bespelen](/wiki/hardware-synth/).

## Gerelateerd

- [MIDI-controllers](/wiki/midi-controllers/)
- [Een hardwaresynth bespelen](/wiki/hardware-synth/)
- [Audio instellen](/wiki/audio-setup/)
