---
source: e5e47ce72e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Il meter di un fader mostra quanto è forte un suono in un dato istante. Per giudicare un brano intero serve anche sapere quanto forte lo si percepisce nel tempo. LYNX SHARE ha entrambi: i meter di picco del Mixer e un misuratore di loudness che segue lo standard usato da emittenti e servizi di streaming (ITU-R BS.1770-4, come nella EBU R 128).

## Le parole

| Nome | Cosa significa |
|---|---|
| Peak | Il livello più alto di un singolo sample. I meter del Mixer lo mostrano, con una breve tenuta e una spia rossa di clip |
| True peak (dBTP) | Il livello più alto che il suono raggiunge tra un sample e l'altro, trovato con oversampling 4x. Può essere più alto del picco dei sample, ed è quello su cui un convertitore o un encoder MP3 può andare in clip |
| LUFS | Unità di loudness, relative al fondo scala. Il suono viene pesato come lo sente l'orecchio, quindi i bassi contano meno. Più alto (più vicino a 0) significa più forte |
| Momentary | Loudness sugli ultimi 0,4 secondi |
| Short-term (`S`) | Loudness sugli ultimi 3 secondi |
| Integrated (`I`) | Loudness dell'intero brano dall'ultimo reset. Il silenzio e le parti molto basse vengono escluse |
| LRA | Gamma di loudness: quanto si muove la loudness nel brano, in LU. Un master pop piatto ha una gamma piccola, un mix cinematografico una grande |
| Correlation | Quanto concordano il lato sinistro e il destro: +1 è mono, 0 è ampio, sotto 0 significa fuori fase e l'ascolto in mono perde suono |

## Misurare il Master

1. Apri `Opzioni › Mixer` e attiva `Misuratore di loudness accanto al Master (LYNX)`. È anche nel menu del Mixer.
2. Suona l'intero brano, con il Master fuori dal rosso.
3. Leggi `S`, `I` e `TP` nel pannello accanto alla strip del Master. `S` è la loudness a breve termine, `I` la loudness integrata dall'ultimo reset e `TP` il true peak. Clicca `Ripristina` per ricominciare.

Il pannello disegna barre con una linea trasversale sulla barra per la loudness integrata. Un valore non mostra nulla finché non è stato misurato abbastanza suono, almeno 3 secondi per il valore a breve termine. Il misuratore è spento per impostazione predefinita e non costa CPU quando è spento.

Il menu `Vista` del Mixer ha anche `Valori di picco sotto i meter (LYNX)`, che stampa il picco più alto sotto ogni strip, e `Barre di correlazione (LYNX)`. `Alt+click` su un meter azzera tutte le spie di clip e le tenute dei picchi in una volta sola.

## Il misuratore completo in Apex Limiter

Clicca `LUFS` in Apex Limiter per vedere loudness momentary, short-term e integrata, la gamma di loudness e il picco. Un riquadro `Target di loudness` disegna una linea sulle barre. Le sue scelte sono `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS` e `-9 LUFS`. Un interruttore sceglie tra picco dei sample e true peak, e `Ripristina` fa ripartire la misura. Vedi [Plugin](/wiki/plugins/).

## A cosa puntare

| Dove viene riprodotto | Un obiettivo comune |
|---|---|
| Servizi di streaming | Circa -14 LUFS integrati. Molti abbassano i brani più forti fino a questo livello circa |
| Broadcast, TV e radio in Europa | -23 LUFS integrati (EBU R 128) |
| Master per club o download ad alto volume | Da -11 a -9 LUFS, che lascia poca gamma dinamica |
| Qualsiasi | True peak sotto -1 dBTP, così il file convertito non va in clip |

Gli obiettivi sono indicazioni, non leggi. Servizi diversi differiscono, e li cambiano. Controlla quello a cui consegni. Un numero più basso non è un brano peggiore: se punti troppo in alto perdi la punch, e il servizio lo abbassa comunque.

Per raggiungere un obiettivo, mixa con il misuratore in funzione, poi usa un limiter o `File › Esporta › Masterizza...` (`Ctrl+Alt+M`). L'esportazione Master offre `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS` e `-23 LUFS`. Mantiene i picchi sotto -1 dB true peak e ti dice cosa ha fatto, per esempio `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## Correlati

- [Mixer](/wiki/mixer/)
- [Esportazione](/wiki/exporting/)
- [Nozioni base del mixaggio](/learn/mixing-basics/)
