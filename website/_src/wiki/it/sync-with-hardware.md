---
source: db58a76a31
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
La sincronizzazione tiene due macchine allo stesso tempo e nello stesso punto del brano. LYNX SHARE può essere il leader (invia) o il follower (riceve un clock). Entrambe le cose stanno nella pagina MIDI: `Opzioni › Impostazioni MIDI...` oppure `F10`.

## Fare da leader: inviare la sincronia

1. Sotto `Dispositivi di uscita`, trova il tuo dispositivo. Clicca `Aggiorna dispositivi` se manca.
2. Spunta `Invia sincronia master`.
3. Scegli cosa inviare nel riquadro accanto:

| Scelta | Cosa invia |
|---|---|
| `MIDI clock` | 24 impulsi per quarto, con Start, Continue, Stop e Song Position Pointer. Ideale per drum machine, sequencer e gear modulare |
| `MTC 24 fps`, `MTC 25 fps` | MIDI Time Code a frequenza cinema o PAL |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop)` | MTC a 30 fotogrammi al secondo |
| `MTC 29.97 fps (non-drop)`, `MTC 29.97 fps (drop)` | MTC a frequenza NTSC |

L'MTC invia il tempo del brano come quarter frame, più un frame completo quando la posizione salta. Usalo con registratori in stile nastro e software video. Usa `MIDI clock` per tutto ciò che lavora a un tempo.

4. Premi play. L'altro dispositivo parte insieme a LYNX SHARE.

`Offset (ms)` sposta la sincronia da -1000 a 1000 ms. Un valore positivo la invia più tardi, uno negativo prima. Usalo quando l'hardware è in ritardo. Ogni uscita ha il proprio offset.

`Invia all notes off` invia un messaggio di all notes off al dispositivo quando LYNX SHARE si avvia e dopo un'esportazione. Quando salti a un nuovo punto con `Reimposta i plugin al trasporto` attivo, invia anche all notes off su ogni canale MIDI (CC 123), così nessuna nota resta appesa.

## Fare da follower: clock esterno

Sotto `Sincronia esterna`, scegli un ingresso in `Sincronia a clock esterno`. L'ingresso viene attivato per te sotto `Dispositivi di ingresso`.

LYNX SHARE segue allora il tempo del clock, Start, Continue, Stop e Song Position Pointer. Fa la media del tempo su qualche beat così non salta a ogni piccola oscillazione di timing, e ignora le variazioni sotto 0,1 BPM. Se si allontana dal beat, rientra con una piccola variazione di velocità. Uno scarto grande lo fa saltare al punto giusto.

`Offset della sincronia esterna (millisecondi)` fa suonare LYNX SHARE più tardi con un valore positivo e prima con uno negativo. La riga sotto mostra lo stato: `Nessun clock`, `Pronto, nessun clock`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM` oppure `Clock troppo veloce!`.

## Da sapere

- LYNX SHARE segue anche il MIDI Time Code sullo stesso ingresso quando non arriva MIDI clock: parte dalla posizione del timecode, suona al tempo del progetto (l'MTC non ha tempo), resta entro due fotogrammi e si ferma quando il timecode si ferma. La riga sotto mostra allora "Segue il MIDI Time Code" e la posizione.
- Un tempo impostato dal clock non ridimensiona le clip audio. Imposta il tempo finale nel progetto se ti serve che l'audio corrisponda.
- Puoi inviare la sincronia e anche suonare note a un synth hardware. Vedi [Suonare un synth hardware](/wiki/hardware-synth/).

## Correlati

- [Controller MIDI](/wiki/midi-controllers/)
- [Suonare un synth hardware](/wiki/hardware-synth/)
- [Configurazione audio](/wiki/audio-setup/)
