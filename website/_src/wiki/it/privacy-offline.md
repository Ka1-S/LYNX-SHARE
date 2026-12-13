---
source: 6efa5a9d61
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE non ha telemetria, analytics, pubblicità, account né controllo della licenza. Quasi tutto resta sul tuo computer. Questa pagina elenca le poche volte in cui si connette, e come fermarle tutte. La politica completa è [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Cosa contatta LYNX SHARE

| Cosa | Dove | Quando | Come disattivarlo |
|---|---|---|---|
| Controllo aggiornamenti | L'elenco pubblico delle release di GitHub | Qualche secondo dopo l'avvio, al massimo ogni tre ore, e solo se l'hai lasciato attivo nella scheda di benvenuto | `Opzioni › Impostazioni generali...`, togli la spunta a `Cerca aggiornamenti automaticamente` |
| Download dell'aggiornamento, `Go back to...` | Le release del progetto su GitHub | Solo quando fai clic | Non cliccare |
| Report di crash | `lynx-share.com` | Solo quando clicchi `Invia`, o hai scelto `Invia sempre` | `Opzioni › Impostazioni generali...`, `Report di crash`, `Non inviare mai` |
| Modello per gli stem | Hugging Face | Una volta, solo dopo che scegli `Estrai stem dal sample` e accetti il download. Il tuo audio non viene caricato | Non accettare |
| Sessione dal vivo | `relay.lynx-share.com` | Solo mentre sei in una sessione dal vivo. È cifrata end-to-end e il relay non può leggerla | Esci dalla sessione |

Un pacchetto (`Invia progetto...`, `Unisci una parte...`) è un file e non usa la rete. L'opzione `Controllo remoto` ascolta solo sul tuo computer (`127.0.0.1`), e la scansione dei plugin e la sandbox sono locali.

I link nel menu `Aiuto`, nella finestra Supporto, in `Informazioni sul progetto` e il link per la traduzione aprono il tuo browser web solo quando li clicchi. La connessione la fa allora il browser, non LYNX SHARE.

I plugin di terze parti sono altri programmi. Possono controllare le licenze o aprire negozi di preset per conto loro, anche mentre vengono scansionati. LYNX SHARE non può impedirlo dall'interno.

## Usarlo offline

Per un computer senza rete, o per la sandbox di chi crea pacchetti, imposta la modalità offline. Resta attiva qualunque cosa dicano le impostazioni.

- Imposta la variabile d'ambiente `LYNX_OFFLINE=1` (funzionano anche `true`, `yes` e `on`), oppure
- avvia il programma con `--offline`, per esempio `LYNX.exe --offline`.

Allora LYNX SHARE non apre nessuna connessione di rete per conto suo:

- il controllo degli aggiornamenti non viene eseguito, e `Aggiorna` e `Go back to...` dicono che il programma è offline;
- `Avvia sessione live...` e `Partecipa a una sessione live...` sono disattivati con una nota;
- un report di crash non viene mai inviato. Aspetta nella cartella delle impostazioni e parte più tardi, se la modalità è spenta e sei d'accordo;
- il modello per gli stem non viene scaricato. Se è già installato, funziona come al solito. Per usarlo offline, copia il file nella cartella dei modelli.

`Invia progetto...` e `Unisci una parte...` funzionano comunque. La modalità non cambia nessuna impostazione: senza la variabile, la stessa installazione si comporta come prima. Non c'è un interruttore per questa modalità nelle Impostazioni. LYNX SHARE non la avvia né la ferma per te.

Anche senza la modalità, LYNX SHARE si avvia e funziona completamente senza rete. Niente la aspetta all'avvio, e un controllo degli aggiornamenti fallito è silenzioso.

## Correlati

- [Aggiornamenti, canali e ritorno indietro](/wiki/updates/)
- [Sessioni online](/wiki/online-sessions/)
- [Riga di comando](/wiki/command-line/)
- [Sostieni il progetto](/wiki/support/)
