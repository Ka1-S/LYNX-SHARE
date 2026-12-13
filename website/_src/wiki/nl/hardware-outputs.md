---
source: 5fd4d910c0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Twee tools brengen geluid van LYNX SHARE naar echte hardware. `Audio-uitvoerdoel` stuurt een insert naar de uitgangen van je audio-interface. `Hardware Insert` is een effect dat het geluid naar buiten stuurt, weer terugneemt en uitlijnt met de rest van de mix.

Beide hebben een audioapparaat met meer dan één uitgang of ingang nodig. Kies dat eerst in [Audio instellen](/wiki/audio-setup/).

## Een insert naar een uitgang sturen

1. Open de [Mixer](/wiki/mixer/) en selecteer een insert.
2. Klik in het effectenpaneel op het uitgangsvak onderaan. Het menu heeft als kop `Audio-uitvoerdoel`.
3. Open `Naar hardware-uitgang sturen (optioneel)`. Op de Master heet het `Hardware-uitgang`.
4. Kies een `Stereopaar`, of een enkele uitgang onder `Mono (één uitgang)`.

De insert speelt nog steeds via de Master. De hardware-uitgang is een extra kopie van zijn signaal na de fader. Die is vertraagd zodat hij gelijk blijft lopen met de Master.

Voor een enkele uitgang heeft elk kanaal een klein menu:

| Keuze | Wat eruit gaat |
|---|---|
| `Som van L + R (mono)` | Links en rechts gemengd. Een gecentreerd geluid behoudt zijn niveau |
| `Alleen linkerkant` | De linkerkant |
| `Alleen rechterkant` | De rechterkant |

`Terug naar alleen Master` verwijdert de extra uitgang. Op de Master gaat `Terug naar de standaarduitgang` terug naar het eerste paar, en `(geen)` zet de eigen uitgang van de Master uit. Een keuze die het apparaat niet heeft, wordt getoond als `(ontbreekt)`. De opmerking onder de lijst herinnert je eraan wanneer je apparaat maar 2 uitgangen heeft.

Gebruik dit voor koptelefoonmixen, monitorcontrollers en live-opstellingen. `Bestand › Exporteren` kan ze ook allemaal naar één bestand schrijven: zet in het exportvenster `Kanalen` op `Hardware-uitgangen, elk één kanaal (LYNX)`.

## Een track door outboard-apparatuur sturen

`Hardware Insert` is een extra van LYNX SHARE. Voeg het toe aan een effectslot zoals elk effect.

| Regelaar | Wat het doet |
|---|---|
| `Sturen`, `Return` | Niveau heen en niveau terug, 24 dB naar beide kanten |
| `Dry/wet` | `Dry/wet` op zijn standaardwaarde stuurt alleen de return door. Draai het lager om het origineel erbij te mengen |
| `Inverteren` | Draait de fase van de return om |
| `Uitgang`, `Output mono` | De apparaatuitgang waar je apparatuur op is aangesloten, als paar of mono |
| `Ingang`, `Input stereo` | De apparaatingang waarop de return terugkomt, als paar of als één kanaal |
| `Ping` | Meet de round trip |

Doe dit één keer per opstelling:

1. Sluit de uitgang met een kabel aan op je apparatuur en de apparatuur terug op een ingang.
2. Kies `Uitgang` en `Ingang`. Zolang je dat niet doet, zegt de editor `Kies de uitgang en de ingang waarop je apparatuur is aangesloten`.
3. Klik op `Ping`. LYNX SHARE stuurt een paar klikken uit en luistert ernaar op de return. Het venster toont de round trip in samples en in milliseconden, en daarna `Gemeten: vertraging gecompenseerd`.

De round trip wordt gemeld als de vertraging van de plugin, zodat de andere tracks met hetzelfde bedrag worden vertraagd en alles in de maat blijft. Mislukt een ping, dan zegt het venster waarom: er kwam geen klik terug (controleer de kabel en het returnniveau), er ontbraken klikken, of de round trip was niet stabiel.

Als je het audioapparaat of de buffergrootte wijzigt, klopt de gemeten tijd niet meer. LYNX SHARE vraagt `Nu pingen` of `Later` zodra het dat merkt, en de insert zegt `Gemeten voor een andere audio-instelling`.

## Exports

Apparatuur kan niet sneller lopen dan de song, dus een gewone export stuurt het droge signaal door een Hardware Insert, nog steeds vertraagd om uitgelijnd te blijven. Vink `Realtime via de hardware renderen` aan in het exportvenster om de return in het bestand te houden. De export duurt dan even lang als de song en het transport moet met rust worden gelaten. Zie [Exporteren](/wiki/exporting/).

## Gerelateerd

- [Mixer](/wiki/mixer/)
- [Audio instellen](/wiki/audio-setup/)
- [Opnemen](/wiki/recording/)
