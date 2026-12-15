---
source: b00f9c203e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## De Mixer

![De Mixer met één kanaal per track](/assets/img/learn/mixing-basics-1.webp)

1. Open de Mixer met `F9`. Elke track heeft een strip: naam, pan, fader, mute, solo en meter.
2. De Master-strip, links, is wat je hoort en wat een export schrijft.

## Niveau en pan

![Een fader omlaag getrokken](/assets/img/learn/mixing-basics-2.webp)

1. Sleep een fader om het niveau van de track in te stellen. Stel eerst de niveaus in, vóór alle effecten.
2. De knop boven de fader zet de track naar links of rechts.

Als je een geluid pant, verandert ook zijn niveau een beetje. In LYNX SHARE speelt een track die in het midden staat, net als in FL Studio, op zijn normale niveau (0 dB). Hoe verder je de knop draait, hoe luider de kant wordt waarheen je draait, tot 3 dB luider helemaal aan de rand, terwijl de andere kant tot niets wegsterft. Een geluid dat hard links of rechts staat, is dus iets luider dan hetzelfde geluid in het midden. Houd dat in gedachten als je niveaus instelt, en controleer de balans opnieuw nadat je iets ver naar buiten hebt gepand.

Dit is de panwet `Cirkelvormig` van FL Studio. Projecten kunnen in plaats daarvan de wet `Driehoekig` gebruiken, waarbij de luidere kant nooit een boost krijgt. De keuze staat in `Opties › Projectinstellingen (tempo, maatsoort)...`, onder `Panwet`. Een project uit FL Studio brengt zijn eigen instelling mee.

## Mute, solo en de meter

![Solo op één track](/assets/img/learn/mixing-basics-3.webp)

1. De groene schakelaar mute een track; klik er nog eens op om hem te unmuten.
2. `S` zet de track op solo: je hoort alleen die. Klik er nog eens op om alles te horen.
3. Let op de Master-meter: houd de luidste pieken uit het rood.

## Headroom

1. Binnen LYNX SHARE kan een track of de Master zonder schade boven 0 dB komen: de mix wordt berekend met veel meer ruimte dan een bestand heeft.
2. Wat LYNX SHARE verlaat, heeft een plafond. De geluidskaart en 16-bit- of 24-bit-, MP3-, OGG- en M4A-exports knippen elke sample boven volle schaal af op volle schaal. Er zit geen soft clipper op de Master, dus luide overs klinken hard. Een 32-bit float WAV houdt ze.
3. Laat een paar dB headroom: zet liever de faders lager dan de Master hoger, of zet een limiter aan het eind van de Master.

Zie ook [Mixer](/wiki/mixer/).
