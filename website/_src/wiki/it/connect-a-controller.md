---
source: 75dc973e74
review: machine-translated, native review due in 0.1.36 (round 193a)
---
Qualsiasi tastiera MIDI o controller a pad funziona con LYNX SHARE. Alcuni si configurano da soli. Gli altri richiedono pochi clic per manopola o pulsante.

## 1. Attivalo

1. Collega il controller e apri `Opzioni › Impostazioni MIDI...` (`F10`).
2. Spuntalo sotto `Dispositivi di ingresso`. Se non è nell'elenco, fai clic su `Aggiorna dispositivi`.
3. Suona un tasto. Il canale selezionato nel [Channel Rack](/wiki/channel-rack/) suona.

Un controller mostra spesso due o più porte. La prima di solito trasmette i tasti e i pad. Una seconda, spesso con `DAW`, `MCU` o `MIDIIN2` nel nome, trasmette i pulsanti di trasporto, i fader e le luci. Spuntale entrambe.

## 2. Guarda se si configura da solo

Guarda `Tipo di controller` accanto a ogni porta.

- Il nome di un profilo tra parentesi: pulsanti, fader, manopole, pad e luci sono configurati. Vai al passo 5.
- `Controller generico`: il tuo controller suona le note. Collega gli altri controlli come nei passi 3 e 4.

Questi hanno un profilo. La maggior parte funziona attraverso una seconda porta e alcuni richiedono un'impostazione sul dispositivo.

| Controller | Cosa fare prima |
|---|---|
| Arturia MiniLab 3 | Attiva la sua porta `MiniLab 3 MCU` |
| Arturia KeyLab Essential mk3 | Nel MIDI Control Center di Arturia, imposta la modalità DAW su Mackie Control e attiva la porta `MCU/HUI` |
| Novation Launchkey MK3 | Spunta la sua seconda porta (`DAW`) |
| Akai APC Key 25 mk2 | Spunta la sua seconda porta |
| Korg nanoKONTROL2 | Avvialo in una modalità Mackie Control, poi scegli il suo tipo a mano |
| Un altro controller con una modalità Mackie Control | Mettilo in quella modalità. Se non viene riconosciuto dal nome, scegli `Mackie Control Universal` a mano |

I profili sono stati scritti dai documenti dei produttori. Non sono ancora stati provati su un dispositivo reale, quindi [facci sapere](https://github.com/Ka1-S/LYNX-SHARE/issues) come funziona il tuo.

L'Akai MPK mini e l'Akai Fire non hanno ancora un profilo. Collegali come nei passi 3 e 4.

## 3. Collegare una manopola o un fader

1. Fai clic con il pulsante destro sulla manopola o sul fader in LYNX SHARE.
2. Scegli `Collegamento rapido: muovi una manopola sul controller (LYNX)`.
3. Muovi la manopola o il fader del tuo controller. Ora è collegato, e il collegamento viene salvato con il progetto.

Per le manopole di uno strumento, apri lo strumento e fai lo stesso su ogni manopola.

## 4. Collegare play, stop, registrazione e clip

1. Scegli `Opzioni › Modalità di assegnazione MIDI`. Nel [Clip-launch layout](/wiki/layouts/) premi `Ctrl+M`.
2. Tutto ciò che si può mappare è colorato. Fai clic su play, stop o registrazione. Nel Clip-launch layout puoi fare clic anche su una clip, una scena o `Registrazione di sessione`.
3. Premi il pulsante o il pad del tuo controller.
4. Disattiva `Modalità di assegnazione MIDI` allo stesso modo. Ora le mappature funzionano.

Se i pulsanti di trasporto della tua tastiera possono inviare MMC (MIDI Machine Control), sceglilo sulla tastiera, con il numero di dispositivo 127 (tutti) o 0. Play, stop e registrazione funzionano allora senza collegare nulla, e riavvolgimento e avanzamento si spostano di una battuta. Una pressione che arriva sia come MMC sia come nota mappata conta una volta sola. Il suo interruttore è `Riproduzione, stop e registrazione dai pulsanti MMC (LYNX)` nelle impostazioni MIDI, attivo per impostazione predefinita.

## 5. Suonare le clip con i pad

Scegli `Vista › Layout › Clip-launch (Ableton Live)` per vedere la griglia delle clip. Con un Akai APC Key 25 mk2 o un Novation Launchkey MK3 i pad ne mostrano una parte. Con qualsiasi altro controller, mappa i pad che vuoi come nel passo 4.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Passare i pad dagli step alle clip | Shift + Play | Device Lock |
| Suonare una clip, o registrare in uno slot vuoto di una traccia armata | Il suo pad | Il suo pad |
| Suonare una scena | Scene Launch, un pulsante per riga | Il pulsante `>` suona la riga superiore |
| Fermare | Un pulsante di traccia, o Stop All Clips | Stop / Solo / Mute ferma tutte le clip |
| Passare ad altre tracce e scene | Shift + i pulsanti di traccia da 1 a 4 | I pulsanti di traccia e di scena |

Un pad acceso contiene una clip. Diventa verde mentre la clip suona, lampeggia mentre la clip aspetta il suo turno ed è rosso mentre registra.

## Se non succede nulla

- Su Windows molti controller possono essere usati da un solo programma alla volta. Chiudi gli altri programmi musicali e l'app del produttore, poi fai clic su `Aggiorna dispositivi`.
- Le luci restano spente: leggi la riga accanto a `Tipo di controller`. Indica la porta a cui vengono inviate le luci.
- Una manopola o un fader di un profilo all'inizio non fa nulla: prende il controllo quando raggiunge il valore sullo schermo, così niente salta. Quello che hai collegato a mano cambia subito il valore. Attiva `Pickup (modalità takeover)` nelle impostazioni MIDI perché aspetti anche lui.

Qualcosa non va con il tuo? [Faccelo sapere](https://github.com/Ka1-S/LYNX-SHARE/issues).

## Correlati

- [Controller MIDI](/wiki/midi-controllers/)
- [Layout](/wiki/layouts/)
- [Registrazione](/wiki/recording/)
- [Suona un synth hardware](/wiki/hardware-synth/)
