---
source: 46951eab95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Salva con nome

![Il progetto salvato come My beat](/assets/img/learn/save-backups-1.webp)

1. Scegli `File › Salva con nome...` e dai un nome al progetto. Un progetto LYNX (.lynx) conserva i pattern, il Mixer, i plugin e le loro impostazioni, e rimanda ai suoi sample e alle sue registrazioni, che restano file a sé.
2. Da quel momento `File › Salva` (`Ctrl+S`) salva sopra. Il file sostituito va nei backup.

## Salva nuova versione

![Salvato come nuova versione](/assets/img/learn/save-backups-2.webp)

1. Stai provando un'idea? `File › Salva nuova versione` (`Ctrl+N` nel layout Pattern, come in FL Studio; `Ctrl+Alt+S` in ogni layout) salva il progetto come My beat_2, accanto al primo, e continui a lavorare lì.
2. LYNX scrive anche dei backup mentre lavori, quindi un crash o un errore costa poco.

## Versioni e backup

![La finestra Versioni](/assets/img/learn/save-backups-3.webp)

1. `File › Versioni...` elenca le versioni salvate e i backup di questo progetto, dalla più recente.
2. Scegline una e clicca `Apri come copia`: si apre come un nuovo progetto non salvato, e i file restano come sono. `Etichetta...` le aggiunge una nota.
3. `File › Ripristina l'ultimo backup...` sostituisce il progetto aperto con il suo backup più recente. Il file del progetto cambia solo quando salvi.

## Salva una copia per un LYNX più vecchio

Un amico con una versione più vecchia di LYNX SHARE non sempre riesce ad aprire un progetto di una versione più nuova, e un progetto salvato da una versione più nuova può non aprirsi dopo che sei tornato indietro. In entrambi i casi, fai una copia per la versione più vecchia.

1. Apri il progetto e scegli `File › Salva una copia per un LYNX precedente...`.
2. Sotto `Per`, scegli la release, per esempio `LYNX SHARE 0.1.33`. La finestra elenca quello che quella release non può mantenere. I cambiamenti di suono vengono elencati per primi sotto `Potrebbe suonare diversamente lì:`, poi `Escluso (il suono resta):`. Se dice `Non si perde nulla`, la copia contiene tutto il progetto.
3. Clicca `Salva copia...` e scegli dove salvarla.

Il progetto aperto e il suo file non cambiano. La copia è un normale file `.lynx`. Un effetto o uno strumento che la vecchia release non ha diventa al suo posto un sostituto spento o semplice, così gli slot successivi mantengono il loro ordine. L'elenco mostra questi casi.

La finestra offre le release che hanno cambiato il formato del progetto: 0.1.33, 0.1.32, 0.1.31, 0.1.30, 0.1.28 e 0.1.27. Le release che non sono nell'elenco (0.1.29 e tutte quelle prima della 0.1.27) non vengono offerte.

## Sposta un progetto su un altro computer

1. Sample e registrazioni sono file accanto al `.lynx`, non al suo interno. `File › Raccogli tutto e salva` copia nella cartella del progetto quelli che stanno fuori e salva; spunta `File › Raccogli e salva sempre` per farlo a ogni salvataggio.
2. `File › Esporta › Pacchetto di loop zippato...` scrive un unico `.zip` con il progetto e tutti i file che usa: copia quel file sull'altro computer.
3. `File › Apri la cartella del progetto` mostra dove si trovano il progetto e i suoi file.

Vedi anche [Annulla e cronologia](/wiki/undo-history/).
