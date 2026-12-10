---
source: 0bccef2fdb
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Un canale `MIDI Out` non produce suono da solo. Invia MIDI a una tastiera, un modulo sonoro o una drum machine che colleghi al computer. LYNX SHARE invia le note nel momento in cui le sentiresti, così l'hardware resta a tempo con il resto del brano.

## Configurazione

1. Collega il synth. Apri `Opzioni › Impostazioni MIDI...` (`F10`). Sotto `Dispositivi di uscita` il tuo dispositivo dovrebbe essere elencato. Se non lo è, clicca `Aggiorna dispositivi`. La pagina dice `Nessun dispositivo di uscita MIDI trovato.` quando non c'è nulla collegato.
2. Dai al dispositivo un numero di `Porta`, per esempio 1. Il numero è solo un nome che collega i canali ai dispositivi.
3. Nel [Channel rack](/wiki/channel-rack/), clicca il riquadro `+ aggiungi canale` e aggiungi `MIDI Out`. Si trova nel menu degli strumenti sotto `MIDI`.
4. Apri il canale. Imposta la sua `Porta` sullo stesso numero e scegli il canale MIDI su cui ascolta il tuo synth (da 1 a 16).
5. Scrivi le note per il canale nel [Piano roll](/wiki/piano-roll/), oppure suonalo. Il synth le suona.

Una porta può avere più dispositivi, e un dispositivo può essere suonato da più canali. Anche i plugin la cui porta di ingresso MIDI ha lo stesso numero suonano il canale.

## Cosa invia il canale

La finestra mostra 72 controlli su 8 pagine, 9 manopole per pagina.

| Elemento | Cosa fa |
|---|---|
| Note | Note on e note off. `Associa il colore della nota al canale MIDI` invia ogni nota sul canale del suo colore |
| Patch e `Bank MSB / LSB` | Program change, con un bank select facoltativo prima |
| Controlli | Ogni manopola invia un controller (CC), RPN, NRPN, aftertouch di canale o una nota. Clic destro su una manopola e scegli `Configura...` per impostare `Tipo`, `Controller`, `Estensione` e `Canale forzato` |
| `Invia pan, volume e intonazione` | Pan, volume e intonazione propri del canale escono come CC 10, CC 7 e pitch bend |
| `Ripristina` | Invia all controllers off (CC 121) e il resto del reset |
| `Invia ora tutti i valori dei controlli` | Nel menu `Opzioni`. Invia di nuovo il valore di ogni controllo attivo |

Le manopole si muovono con le clip di automazione e gli eventi del pattern, come qualsiasi altra manopola. `Preset` carica e salva un insieme di controlli come preset `.fst` di FL Studio. I tuoi preset sono sotto `I miei preset`.

## Temporizzazione

LYNX SHARE calcola quando sentiresti ogni nota: l'inizio del blocco, più il buffer, più la latenza di uscita del dispositivo audio, più il ritardo dei plugin che la precedono. Invia il messaggio in quel momento. Se anche il suono del tuo synth passa dal dispositivo audio, i due restano insieme.

Le note tenute premute quando fermi la riproduzione vengono terminate, così nulla resta appeso.

## Cosa non funziona ancora

- I messaggi SysEx non vengono inviati alle porte hardware.
- Su Linux un messaggio può partire con qualche millisecondo di ritardo. È più affidabile con la priorità real-time impostata, come in [Configurazione audio](/wiki/audio-setup/).
- Non c'è uno strumento combinato che invia MIDI a un synth e riporta indietro il suo audio con compensazione del ritardo. Collega l'audio del synth a un ingresso e usalo su un insert del Mixer, oppure usa un [Hardware Insert](/wiki/hardware-outputs/).
- Il percorso è stato provato senza una porta reale, con un sostituto. Segnalalo se non funziona con il tuo dispositivo.

Per sincronizzare anche il clock del synth, vedi [Sincronizzazione con l'hardware](/wiki/sync-with-hardware/).

## Correlati

- [Sincronizzazione con l'hardware](/wiki/sync-with-hardware/)
- [Controller MIDI](/wiki/midi-controllers/)
- [Channel rack](/wiki/channel-rack/)
- [Invio a hardware esterno](/wiki/hardware-outputs/)
