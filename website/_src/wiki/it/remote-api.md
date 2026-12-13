---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
La Remote API è una piccola interfaccia locale per script, editor e altri programmi. Con essa, un programma sul tuo computer può leggere il progetto aperto, avviare e fermare la riproduzione, cambiare il tempo e modificare pattern, canali, plugin e la Playlist. È pensata per chi scrive i propri strumenti. Non ti serve per fare musica.

È disattivata per impostazione predefinita, e non è la stessa cosa dei [collegamenti ai controller](/wiki/midi-controllers/) che legano una manopola a un controller MIDI.

## Attivarla

1. Apri `Opzioni › Impostazioni generali...`.
2. Nella sezione `Controllo remoto`, spunta `Consenti ad altre app di questo PC di controllare LYNX (API remota)`.
3. La riga sotto dice `Controllo remoto attivo — i client locali possono leggere e modificare questo progetto.`

Togli la spunta per fermarla. L'ascolto si chiude allora e il file che permette ai programmi di trovarla viene rimosso. Un programma che avvia LYNX SHARE per te può impostare invece `LYNX_CONTROL_ENABLED=1`.

## Cosa la rende sicura

- Ascolta solo su `127.0.0.1`, il tuo computer. Niente sulla rete può raggiungerla. Vedi [Privacy e modalità offline](/wiki/privacy-offline/).
- Un programma deve dimostrare di conoscere un segreto che LYNX SHARE scrive in un file privato nella cartella delle impostazioni (`control/connection.json`) a ogni avvio dell'ascolto. Solo il tuo utente può leggere quel file. Trattalo come una password: non incollarlo mai in una chat o in un prompt.
- Un programma che modifica il progetto deve dire quale progetto e quale revisione ha letto. Se nel frattempo hai cambiato qualcosa, la modifica viene rifiutata con il codice `changed` e non viene scritto nulla.
- Le modifiche vengono rifiutate mentre registri o tieni premuto il mouse su un controllo. Quasi tutte le modifiche a pattern, canali, plugin e Playlist richiedono anche che la riproduzione sia ferma.
- Ogni modifica accettata è un passo nella [cronologia di annullamento](/wiki/undo-history/), così puoi annullarla.

## Per sviluppatori

La descrizione completa è in [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md): l'handshake, ogni operazione, i limiti e i codici di errore. `examples/remote_control.py` nel sorgente è un client che usa solo la libreria standard di Python. Per impostazione predefinita legge soltanto lo stato.

## Correlati

- [Controller MIDI](/wiki/midi-controllers/)
- [Impostazioni](/wiki/settings/)
- [Riga di comando](/wiki/command-line/)
