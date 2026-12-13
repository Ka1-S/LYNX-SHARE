---
source: 47827f9132
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
L'MPE (MIDI Polyphonic Expression) permette a ogni nota di avere il proprio bend, slide e pressione, come suonano un Seaboard, un Linnstrument o un Push 3. È un'aggiunta di LYNX SHARE: FL Studio non ha un interruttore MPE. LYNX SHARE mappa l'MPE sulle proprietà delle note che il Piano Roll ha già.

## In cosa si trasforma ogni gesto

| Sul controller | Messaggio MIDI | Proprietà della nota | Dove la vedi |
|---|---|---|---|
| Far scorrere il dito di lato o piegare il tasto | Pitch bend sul canale proprio della nota | `Intonazione fine`, in cent | Il riquadro delle corsie del Piano Roll: `Intonazione fine` |
| Far scorrere il dito su e giù (slide, timbro) | CC 74 | `Mod X` | Il riquadro delle corsie: `Mod X` |
| Premere più forte dopo il tocco | Channel pressure | `Mod Y` | Il riquadro delle corsie: `Mod Y` |

Le scale:

- Pitch bend: l'escursione del bend del canale membro è di 48 semitoni, il valore predefinito della specifica MPE. L'intonazione fine contiene da -120 a +120 cent, quindi un bend ampio viene tagliato a 1,2 semitoni.
- CC 74: il centro (64) è `Mod X` 0,5, il centro. I valori più bassi scendono verso 0, quelli più alti salgono verso 1.
- Pressione: nessuna pressione è `Mod Y` 0,5, pressione piena è 1. Un `Mod Y` sotto 0,5 non invia pressione.

## Attivarlo

1. Apri `Opzioni › Impostazioni MIDI...` (`F10`).
2. Trova il dispositivo. Nella prima lista, che riporta `Qualsiasi canale MIDI`, scegli `Controller MPE` (alla fine della lista).
3. Nel riquadro accanto scegli i canali membro, da `Canale 2` a `Channels 2-16`. La zona bassa MPE usa il canale MIDI 1 come canale master e i canali da 2 in su come una nota ciascuno.
4. Suona. Seleziona nel [Channel Rack](/wiki/channel-rack/) un canale con uno strumento che segue i valori.

Il Sampler e il synth integrato di LYNX SHARE seguono l'intonazione fine, `Mod X` e `Mod Y`. Un plugin di terze parti riceve l'MPE quando `MPE` è attivo sotto `MIDI` in `Impostazioni del wrapper` della finestra del plugin. Ogni nota esce allora sul proprio canale MIDI, da 2 a 16, con l'intonazione fine come pitch bend di quel canale, `Mod X` come CC 74 e `Mod Y` come pressione. I plugin che leggono l'accordatura per nota di VST3 ricevono l'intonazione in quel modo.

## Registrazione e modifica

Le note registrate conservano un solo valore per ciascuno dei tre, per nota. Appaiono come normali note nel [Piano Roll](/wiki/piano-roll/), e il riquadro delle corsie le modifica.

Nella vista clip del Clip-launch layout, la scheda `MPE` mostra le curve di ogni nota. I set di Live con espressione per nota si aprono con le loro curve. La scheda ha corsie per `Slide`, `Pressione`, `Velocity` e `Velocity di rilascio`, scelte dal menu `Mostra corsia:`. In una corsia, clicca la linea per aggiungere un punto, trascina un punto per spostarlo e fai doppio clic per eliminarlo. `B` è la Draw Mode: trascina per disegnare la curva. Le curve coprono pitch bend, slide e pressione.

## Limiti

- È supportata solo la zona bassa.
- L'MPE va solo a intonazione fine, `Mod X` e `Mod Y`. Non è un instradamento generale di modulazione per voce.
- Non è stato confrontato con un riferimento registrato da un altro programma, né provato con un vero controller MPE nei test propri di LYNX SHARE.

## Correlati

- [Controller MIDI](/wiki/midi-controllers/)
- [Piano Roll](/wiki/piano-roll/)
- [Layout](/wiki/layouts/)
