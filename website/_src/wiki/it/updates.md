---
source: 81cb31fc74
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE viene aggiornato spesso. Può dirti quando esce una nuova versione, installarla e rimettere la precedente se la nuova non fa per te. Non c'è nessun account e nessun server di LYNX in tutto questo: l'elenco delle versioni arriva dalla pagina pubblica delle release del progetto su GitHub.

## Come funziona il controllo

La prima volta che avvii LYNX SHARE, la scheda di benvenuto mostra `Cerca aggiornamenti automaticamente`, spuntato. Non viene chiesto nulla prima che tu risponda alla scheda. Dopo, qualche secondo dopo ogni avvio, LYNX SHARE legge l'elenco delle release e confronta il numero più recente con il proprio. L'elenco viene conservato per tre ore, quindi il controllo interroga al massimo una volta in quel tempo.

Quando esiste una versione più recente, una barra sotto la barra degli strumenti dice `LYNX SHARE <version> è disponibile`. Ha `Novità`, un pulsante `Aggiorna` (oppure `Scarica...`, vedi sotto), `Salta questa versione` e un pulsante di chiusura che nasconde la barra fino al prossimo avvio. `Aiuto › Novità di questa versione...` apre le note di rilascio sul sito.

Per disattivare il controllo automatico, apri `Opzioni › Impostazioni generali...` e togli la spunta a `Cerca aggiornamenti automaticamente` nella sezione `Aggiornamenti`. `Cerca ora` lì e `Aiuto › Cerca aggiornamenti...` controllano in qualsiasi momento. Se un controllo fallisce, te lo dice solo un controllo manuale; quello automatico resta in silenzio.

## Canali

`Opzioni › Impostazioni generali...` ha due canali in `Aggiornamenti`. `Stabile (solo versioni finali)` offre solo versioni finali. `Beta (anche versioni di prova)` offre anche versioni di prova, che arrivano prima e possono avere più bug. Finché non scegli, una versione di prova segue il canale Beta e una versione finale il canale Stabile. LYNX SHARE offre solo una versione con un numero più alto del tuo. Una build e la sua release sono la stessa versione, quindi alla 0.1.34 non viene offerta la 0.1.34-beta.

## Cosa fa `Aggiorna`

| La tua build | Cosa succede |
|---|---|
| Installer per Windows | Scarica il nuovo installer, chiede di salvare il progetto, lo installa e riparte |
| Zip portatile per Windows | Dalla 0.1.36: scarica la nuova versione, chiede di salvare il progetto, sostituisce i file del programma e riparte. I tuoi file nella cartella restano. Se non si può scrivere nella cartella, lo zip va nella tua cartella Download |
| macOS | Scarica la nuova versione, chiede di salvare il progetto, sostituisce l'app e riparte. Se non si può scrivere nella cartella dell'app, il `.dmg` va nella tua cartella Download |
| AppImage per Linux | Aggiorna sul posto il file AppImage, scaricando solo ciò che è cambiato quando può |
| `.tar.gz` per Linux | `Scarica...` apre la pagina della release nel browser |
| Microsoft Store | Lo aggiorna lo Store. Questa build non ha controllo né barra di aggiornamento |

Ogni download viene verificato con il `SHA256SUMS.txt` della sua release prima di essere usato. Un file danneggiato viene rifiutato. Dopo un aggiornamento dell'AppImage, la barra offre `Elimina la vecchia copia...` e chiede prima conferma.

## Tornare alla versione precedente

`Aiuto › Torna a <version>...` (anche `Opzioni › Impostazioni generali...`, `Aggiornamenti`) installa la versione che avevi prima dell'ultimo aggiornamento. Se LYNX SHARE non la conosce, la voce diventa `Torna alla versione precedente...` e sceglie la release più recente più vecchia della tua.

1. Scegli la voce. LYNX SHARE dice quale versione installerà.
2. Clicca `Torna indietro`. Il progetto viene salvato prima e riaperto dopo il riavvio.
3. Parte la versione più vecchia. Il controllo automatico non ti offre subito di nuovo la versione che hai lasciato. `Aiuto › Cerca aggiornamenti...` invece sì.

I progetti salvati con la versione più nuova si aprono comunque in quella più vecchia. LYNX SHARE ti avvisa quando un progetto viene da una versione più nuova. Se qualcosa al suo interno lì non è noto, usa `File › Salva una copia per un LYNX precedente...` prima di tornare indietro (vedi [Salvataggio, versioni e backup](/learn/save-backups/)).

## Offline

Con `LYNX_OFFLINE=1` o l'opzione `--offline`, non viene controllato né scaricato nulla. Vedi [Privacy e modalità offline](/wiki/privacy-offline/).

## Correlati

- [Installare e aggiornare](/wiki/install/)
- [Privacy e modalità offline](/wiki/privacy-offline/)
- [Aggiornamenti](/updates/)
- [Risoluzione dei problemi](/wiki/troubleshooting/)
