---
source: 06619d7a27
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Due extra di LYNX SHARE rendono l'app suonabile senza mouse e tastiera. Entrambi sono spenti finché non li attivi, e si possono ignorare senza alcun costo.

## Touch screen

La modalità touch è pensata per portatili e tablet con touch screen. Il mouse continua a funzionare come prima.

1. Quando LYNX SHARE vede un dito per la prima volta propone `Attiva la modalità touch`. Puoi anche usare `Vista › Modalità touch` nel layout semplice, oppure l'interruttore in `Opzioni › Extra di LYNX...`.
2. Usa le dita.

| Gesto | Cosa fa |
|---|---|
| Tocco | Un clic |
| Trascinamento | Un trascinamento del mouse. Il dito può muoversi fino a circa 10 pixel e contare comunque come un tocco |
| Pressione lunga (circa mezzo secondo) | Un clic destro in quel punto: il menu di ciò che c'è sotto il dito. Funziona in ogni layout |
| Pressione lunga su una manopola | Apre un pop-up del valore con i pulsanti `-` e `+` |
| Due dita che si muovono insieme | Scorre la timeline e l'editor |
| Pizzico | Ingrandisce o riduce la timeline e l'editor |

Nel [layout semplice](/wiki/simple-layout/) la modalità touch rende anche i controlli grandi quanto un dito (come `Controlli grandi (dimensione touch)` nel menu `Vista`). Lo scorrimento con due dita e il pizzico funzionano solo nel layout semplice. Negli altri layout hai tocco, trascinamento e pressione lunga.

Per suonare le note con un dito, vedi la tastiera touch in [Controller MIDI](/wiki/midi-controllers/).

## Controller di gioco

Un controller di gioco comanda il trasporto e si può collegare a qualsiasi controllo. Funziona su Windows con controller in stile Xbox. Sugli altri sistemi, spuntarla mostra `I controller di gioco non sono ancora supportati su questo sistema. Usa invece un controller MIDI.`

1. Collega il controller.
2. Apri `Opzioni › Impostazioni MIDI...` (`F10`) e spunta `Usa un controller di gioco`.
3. LYNX SHARE mostra `Controller di gioco collegato`. Mostra `Controller di gioco scollegato` quando lo scolleghi.

### La mappa predefinita

| Controllo | Cosa fa |
|---|---|
| `A` | Play / stop |
| `B` | Registrazione |
| `X` | Annulla |
| `Y` | Metronomo |
| D-pad su / giù | Traccia precedente / traccia successiva |
| D-pad sinistra / destra | Una battuta indietro / una battuta avanti |
| `LB` / `RB` | Pattern precedente / pattern successivo |
| `Inizio` | La finestra di esportazione |
| `Indietro` (tenuto premuto) | Mostra un'immagine dell'intera mappa |
| `LT` / `RT` | Volume della traccia selezionata giù / su finché sono tenuti premuti, 12 dB al secondo a pressione piena |
| Stick sinistro, sinistra e destra | Il pan della traccia selezionata |
| Stick destro | Libero: collegalo a una manopola qualsiasi |

### Collegare un pulsante o uno stick a un controllo

Ogni pulsante e stick invia anche un controller MIDI sul canale 16. I pulsanti inviano 127 quando premuti e 0 quando rilasciati. Gli stick e i grilletti inviano da 0 a 127, con gli stick centrati a 64.

1. Clic destro su una manopola e scegli `Collegamento rapido: muovi una manopola sul controller (LYNX)`.
2. Muovi lo stick o premi il pulsante sul controller.

Il collegamento funziona come qualsiasi altro [collegamento a un controller MIDI](/wiki/midi-controllers/). I controller usati sono da 102 a 115 per i 14 pulsanti, 20 e 21 per i grilletti e da 116 a 119 per gli assi degli stick.

## Correlati

- [Layout semplice](/wiki/simple-layout/)
- [Controller MIDI](/wiki/midi-controllers/)
- [Impostazioni](/wiki/settings/)
