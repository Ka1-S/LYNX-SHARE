---
source: 548099bc59
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Per suonare un sample a un altro tempo senza cambiarne l'intonazione, LYNX SHARE lo allunga o lo comprime (time stretch). Ci sono diversi modi per farlo e ognuno si adatta a un suono diverso. Il risultato viene calcolato in background e conservato in una cache, quindi la prima riproduzione dopo una modifica può richiedere un momento.

## Dove scegliere la modalità

| Dove | Quali modalità elenca |
|---|---|
| La finestra Channel settings, sezione `Time stretching`, il riquadro `Modalità` | `Ricampiona`, `Generale`, `Batteria / transienti`, `Voce / mono`, `Beat`, `Toni`, `Texture`, `Complesso` |
| La vista clip di una clip audio nel [layout a lancio di clip](/wiki/layouts/), il riquadro della modalità di warp | `Beat`, `Toni`, `Texture`, `Re-Pitch`, `Complesso`, `Complex Pro`, poi sotto una linea `Generale`, `Batteria / transienti`, `Voce / mono` |
| `Strumenti › Macro › Imposta tutti i canali di clip audio su` e `Imposta i canali di clip audio selezionati su` | `Ricampiona`, `Generale`, `Batteria / transienti`, `Voce / mono`, `Beat`, `Toni`, `Texture`, `Complesso` per tutte le clip audio o per quelle selezionate |

Nel layout a lancio di clip il pulsante `Warp` attiva o disattiva l'adattamento al tempo. Quando è spento il sample suona alla sua velocità. Un cambio di modalità lì riguarda solo quella clip: se altre clip suonano lo stesso audio, questa ne riceve una copia propria.

## Le modalità

| Modalità | Ideale per | Note |
|---|---|---|
| `Ricampiona` (`Re-Pitch` nella vista clip) | Suoni in cui un cambio di intonazione va bene, come un rallentamento in stile nastro, riser o effetti sonori | Velocità e intonazione cambiano insieme. Nessun artefatto di stretch e la più leggera per la CPU |
| `Generale` | Mix completi, accordi, pad, tutto ciò che ha molti suoni insieme | La modalità universale di FL. I brani FL importati con un sample che mantiene l'intonazione di solito suonano con questa |
| `Batteria / transienti` | Loop di batteria e suoni percussivi, pizzicati | Mantiene gli attacchi netti. Usala al posto di `Generale` quando acceleri molto un loop di batteria |
| `Voce / mono` | Una voce o uno strumento solo, come una linea cantata o un basso | Morbida per i suoni singoli. Non per i mix completi |
| `Beat` | Loop ritmici con colpi ben definiti | Taglia l'audio in pezzi e sposta i pezzi. Impostazioni: `Preserva` (dove tagliare: sui transienti o su una griglia da 1 battuta a 1/32), `Loop Off / Loop Forward / Loop Back-and-Forth` per ciò che riempie il vuoto quando rallenti, e `Inviluppo dei transienti` (una dissolvenza su ogni pezzo) |
| `Toni` | Linee melodiche singole, basso, strumenti solisti | Tarata sui suoni intonati. Impostazione: `Dimensione grano` |
| `Texture` | Pad, ambienti, suoni rumorosi o complessi, effetti creativi | Uno stretch granulare. Impostazioni: `Dimensione grano` e `Flux` (quanto varia a caso il timing dei grani) |
| `Complesso` | Brani interi e materiale mixato | La modalità generale per mix interi. Con stretch molto ampi può ammorbidire i colpi di batteria |
| `Complex Pro` | Brani interi quando li trasponi anche | Aggiunge `Formanti` (quanto del carattere della voce si mantiene quando trasponi) e `Inviluppo`. Solo nella vista clip |

## Consigli

- Parti dalla modalità che corrisponde al suono. Se il risultato sbava, prova la successiva nella tabella.
- Un piccolo cambio di tempo (circa il 10 percento in più o in meno) funziona in quasi tutte le modalità. Gli stretch ampi mostrano le differenze.
- Per un loop di batteria accelerato al doppio della velocità, `Batteria / transienti` o `Beat` tengono meglio di `Generale`.
- `Re-Pitch` non ha una trasposizione propria, perché la sua intonazione segue la velocità.
- `Texture` e `Complex Pro` hanno un'impostazione `Classic` e una `Misurato` per il comportamento vecchio e quello nuovo. Un progetto salvato prima della 0.1.30 mantiene `Classic`. Il lavoro nuovo usa `Misurato`.

## Quando il tempo risulta dimezzato o raddoppiato

Un rilevatore di tempo può sentire un loop a metà o al doppio della sua velocità reale: un beat a 140 BPM letto come 70 BPM, o un groove a 85 BPM letto come 170 BPM. La clip segue allora il progetto alla velocità sbagliata, e i suoi colpi cadono su una linea della griglia sì e una no, o tra le linee.

- In `Analizza sample` (`Strumenti › Analizza sample...`), `÷2` e `×2` accanto al tempo dimezzano o raddoppiano la lettura prima di usarla.
- `Rileva il tempo` chiede l'intervallo di tempo in cui il sample si trova più probabilmente. Scegli l'intervallo che contiene il tempo reale, o digita il tempo.
- `Auto-warp` prende prima un tempo scritto nel nome del file, come `loop 140 bpm`. Senza, un loop lungo fino a un minuto viene letto come 1, 2, 4, 8 o più movimenti, il numero che si avvicina di più al tempo del progetto. Imposta quindi il tempo del progetto vicino a quello del loop, o scrivi il tempo nel nome del file, prima di avviarlo. Se i marcatori cadono ancora un movimento sì e uno no, annulla con `Ctrl+Z`, correggi il tempo e avvialo di nuovo.

## Modalità di FL Studio e progetti

FL Studio elenca più modalità di stretch di LYNX SHARE. In un progetto di FL Studio, una clip audio mantiene il nome della sua modalità e torna nel `.flp` invariata, ma suona con la più vicina tra le modalità di LYNX SHARE: quelle generali come `Generale`, quelle per batteria o transienti come `Batteria / transienti`, quelle mono o per il parlato come `Voce / mono`. Le modalità slice suonano come `Batteria / transienti`. Il suono non sarà identico a quello di FL Studio, perché il motore è diverso.

I set di Live mantengono la modalità di warp e i marker di warp di ogni clip nell'importazione e nell'esportazione `.als`, vedi [Se vieni da Ableton Live](/wiki/coming-from-ableton/) e [Importare progetti](/wiki/importing-projects/).

## Correlati

- [Playlist](/wiki/playlist/)
- [Channel rack](/wiki/channel-rack/)
- [Se vieni da Ableton Live](/wiki/coming-from-ableton/)
