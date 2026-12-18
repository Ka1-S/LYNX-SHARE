---
source: 6da1c6e236
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La pagina Audio della finestra Impostazioni, senza ancora un dispositivo di uscita scelto](/assets/img/wiki/settings-audio.webp)

La pagina Audio della finestra Impostazioni sceglie dove va il suono e da dove arrivano le registrazioni. Aprila con `Opzioni › Impostazioni audio...`. Anche la configurazione guidata (`Opzioni › Configurazione guidata (lingua, audio, cartelle dei plugin)...`) prova l'uscita audio.

## Far uscire il suono

1. Apri `Opzioni › Impostazioni audio...`.
2. Scegli un `Driver`. La nota sotto il riquadro dice a cosa serve quel driver.
3. Scegli un `Dispositivo di uscita`.
4. Clicca `Riproduci un suono di prova`.
5. Leggi la sezione `Stato`. Mostra il driver in uso, la frequenza di campionamento e la latenza di uscita, oppure `Nessun dispositivo audio aperto: scegli un dispositivo di uscita.`

## Driver

Il riquadro `Driver` elenca i tipi di driver del tuo sistema.

| Sistema | Driver | Cosa fa |
|---|---|---|
| Windows | Windows Audio (shared) | Gli altri programmi mantengono il loro suono. Windows mixa tutti i programmi a passi fissi, quindi il buffer non può scendere sotto quel passo |
| Windows | Windows Audio (shared, low-latency period) | Condiviso, ma chiede a Windows un periodo di mixaggio più corto. Solo alcuni driver lo supportano |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE usa il dispositivo da solo. Gli altri programmi restano muti finché suona |
| Windows | DirectSound (legacy) | Vecchio percorso audio di Windows, con latenza alta. Per quando gli altri falliscono |
| Windows | ASIO | Driver a bassa latenza. Il driver ASIO di un produttore funziona con il suo dispositivo |
| Windows | LYNX ASIO (built in) | Il driver ASIO di LYNX SHARE, per qualsiasi dispositivo, in riproduzione e in registrazione. `Impostazioni del driver...` sceglie la modalità condivisa o esclusiva e i dispositivi |
| macOS | Core Audio | L'audio del sistema, condiviso con gli altri programmi |
| Linux | PipeWire (native) | LYNX SHARE parla direttamente con PipeWire. `System default` segue l'uscita scelta nelle impostazioni audio del sistema |
| Linux | JACK / PipeWire | Per un server JACK già in esecuzione, o per PipeWire con `pipewire-jack` |
| Linux | ALSA | Parla con la scheda audio. `default` o `pipewire` condividono il dispositivo, un dispositivo `hw:` prende la scheda solo per LYNX SHARE |

Su Linux, al primo avvio si apre il primo tra PipeWire, JACK e ALSA che ha dispositivi. Una scelta salvata viene mantenuta.

`JACK / PipeWire` richiede un server JACK in esecuzione (jackd o jackdbus), oppure PipeWire con `pipewire-jack`. Scegli `ALSA` e un dispositivo `hw:` per la latenza più bassa direttamente sulla scheda audio. La guida per Linux, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), ha i dettagli: la configurazione della priorità real-time, la nota su Flatpak (non ha un client JACK autonomo) e come LYNX SHARE appare negli strumenti di PipeWire.

## Le impostazioni della pagina

| Impostazione | Cosa fa |
|---|---|
| `Driver` | Il tipo di driver, dalla tabella qui sopra |
| `Dispositivo di uscita` | Dove suona il Master |
| `Dispositivo di ingresso` | La sorgente per la registrazione audio e per gli ingressi degli insert del Mixer. `(nessuno)` per impostazione predefinita |
| `Frequenza` | Le frequenze che il dispositivo offre |
| `Dimensione del buffer` | Le dimensioni che il dispositivo offre, ognuna con la sua latenza in millisecondi. Buffer più piccoli rispondono più in fretta quando suoni. Quelli più grandi lasciano più spazio alla CPU, con meno click |
| `Impostazioni del driver...` | Apre la finestra del driver stesso (driver ASIO) |
| `Riproduci un suono di prova` | Riproduce un suono di prova attraverso il dispositivo di uscita |
| `Registra l'audio in ingresso` | Registra i primi due canali di ingresso in un nuovo insert quando nessun insert è armato |
| `Formato del file` | Le registrazioni sono WAV a 24 bit o WAV a 32 bit float, alla frequenza di campionamento del dispositivo |
| `Misura l'andata e ritorno` | Riproduce 8 click da `Uscita del ping` a `Ingresso del ping` attraverso un cavo o un loopback e misura il ritardo, così le take finiscono dove le hai suonate. Se i click tornano troppo deboli (per esempio con un'uscita cuffie quasi al minimo), segue per 3 secondi un rumore leggero e il ritardo viene ricavato da quello |
| `Misura di nuovo a ogni apertura del dispositivo` | Per un loopback che resta collegato: l'andata e ritorno può cambiare un po' ogni volta che un driver si avvia, quindi la misura viene ripetuta un secondo dopo l'apertura del dispositivo. Disattivata di default, perché riproduce i click sull'uscita del ping |
| `Regolazione fine (campioni)` | Sposta ogni nuova take. Un valore positivo è più presto nella Playlist |
| `Traccia del metronomo` | La traccia del Mixer su cui suona il metronomo. `---` è il Master. Il click non finisce mai in un export |
| `Suona le note troncate al trasporto` | Suona le note che attraversano la posizione di partenza |
| `Reimposta i plugin al trasporto` | Azzera le code degli effetti quando la riproduzione parte o salta |

## Render ahead

`Elabora in anticipo (meno CPU con buffer piccoli)` è attivo per impostazione predefinita. Si trova nella sezione `CPU` della pagina Audio, insieme a `Smart disable` e alle opzioni multithread. È un extra di LYNX SHARE, non un'impostazione di FL Studio.

Un buffer piccolo va bene per suonare, ma lascia al computer pochissimo tempo per ogni pezzetto di suono. Un progetto pesante può allora crepitare, anche se il suo carico medio è basso. Render ahead dà più spazio alle parti lente.

Quando è attivo, le parti del progetto che nessuno suona dal vivo vengono renderizzate un po' prima, su un altro thread, e messe in una coda d'attesa. La callback audio, il codice che il dispositivo audio richiama, deve allora solo suonare la parte dal vivo e mixare ciò che è pronto. Il suono è identico bit per bit a quello senza. Cambia solo il momento in cui il lavoro viene fatto.

Alcune cose restano sempre in tempo reale, così le senti subito:

- gli insert con un ingresso audio, un'uscita hardware o un insert hardware, e gli insert che stanno registrando
- i canali che stai suonando: i canali selezionati, le note da una tastiera MIDI, tutto ciò che hai appena suonato
- il Master e tutto ciò che le parti dal vivo alimentano, come le mandate
- il metronomo e le finestre dei plugin che mostrano misuratori dal vivo

Per il resto, una modifica fatta mentre suona si sente con un piccolo ritardo: il movimento di una manopola, di un fader, una nota che modifichi in un pattern, o la finestra di un plugin. Al massimo circa 25 ms. Finché continui a girare una manopola, il ritardo si riduce a circa un buffer, e torna a crescere un quarto di secondo dopo che ti fermi.

Fermarti o saltare in giro per il brano butta via ciò che era stato renderizzato in anticipo. Le esportazioni offline non usano mai render ahead.

Disattivalo se hai bisogno di sentire una modifica nello stesso istante con un buffer grande, o se vuoi provare qualcosa rispetto al normale percorso in tempo reale. Se il tuo progetto gira già bene con la tua dimensione del buffer, non noterai differenze.

Per ora non c'è sullo schermo un segno che mostri quando render ahead sta funzionando.

## Quando non c'è suono

- Guarda prima `Stato`. Se nessun dispositivo è aperto, scegli un dispositivo di uscita.
- Prova un altro driver. Su Windows, `Windows Audio (condiviso)` lascia agli altri programmi il loro suono e `DirectSound (obsoleto)` c'è per quando gli altri falliscono.
- Controlla il fader del Master nel [Mixer](/wiki/mixer/) e la manopola `MASTER` nella barra degli strumenti.
- In modalità Pattern suona solo il pattern corrente. Se è vuoto non senti nulla. Premi `L` per la modalità Song.
- Su Linux, se il suono si spezza, `Stato` mostra se il thread audio ha ottenuto la priorità real-time. [Risoluzione dei problemi](/wiki/troubleshooting/) ha la soluzione.

## Se il dispositivo audio si ferma

Un'interfaccia audio può sparire nel bel mezzo di una sessione: si scollega un cavo USB, un driver si riavvia o il sistema rimuove il dispositivo. LYNX SHARE lo tiene d'occhio e non ti lascia nel dubbio.

Cosa succede:

1. LYNX SHARE mostra un avviso, `The audio device {name} stopped`, con il nome del dispositivo.
2. Se stavi registrando, la registrazione si ferma e la take viene conservata. L'avviso lo dice: `Recording stopped and the take is kept.` Ciò che era arrivato nel file prima che il dispositivo sparisse è nella take.
3. Nel frattempo il sistema può passare alla sua uscita predefinita. LYNX SHARE non lo considera una tua scelta.
4. Quando il dispositivo compare di nuovo nell'elenco, LYNX SHARE lo riapre con il driver, la frequenza di campionamento e la dimensione del buffer che aveva. Ci riprova circa ogni 2 secondi e rinuncia dopo circa 20 secondi. Un secondo avviso dice `{name} is back: LYNX SHARE uses it again`.

Se scegli tu un altro dispositivo in `Opzioni › Impostazioni audio...` mentre il primo non c'è, quella scelta resta. LYNX SHARE non torna indietro da solo.

Se non si riapre da solo:

- Controlla che il dispositivo compaia in `Dispositivo di uscita`. Sceglilo di nuovo e clicca `Riproduci un suono di prova`.
- Prova il cavo e un'altra porta USB, poi `Aggiorna dispositivi` nella pagina MIDI per l'hardware MIDI.
- Con un driver che richiede un riavvio (dopo un aggiornamento, per esempio), scegli di nuovo il dispositivo dopo aver riavviato il driver o il computer.

I dispositivi MIDI seguono la stessa idea. Una tastiera che colleghi più tardi compare nell'elenco `Dispositivi di ingresso` senza riavviare.

Se LYNX SHARE termina mentre sta aprendo un dispositivo, per esempio perché il driver si blocca, all'avvio successivo lo segnala dopo il messaggio sulla chiusura inattesa: `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Scegli di nuovo il dispositivo in `Opzioni › Impostazioni audio...` quando il suo driver funziona. [Risoluzione dei problemi](/wiki/troubleshooting/) ha altro.

## Da sapere

- ASIO esiste solo su Windows.
- Con `Windows Audio (condiviso)` il buffer più piccolo è il passo di mixaggio del sistema. La nota sotto il riquadro `Driver` dà il valore per il tuo dispositivo. Per una latenza più bassa usa la modalità esclusiva o un driver ASIO.
- Con PipeWire il buffer va da 32 a 2048 campioni e la frequenza di campionamento da 44,1 a 192 kHz. Se PipeWire mantiene la sua frequenza, ricampiona il flusso di LYNX SHARE.
- Con PipeWire, quando un dispositivo con nome viene scollegato, LYNX SHARE torna a `System default` e mantiene la dimensione del buffer.
- Se PipeWire apre il dispositivo ma non chiede mai audio a LYNX SHARE, dopo un secondo e mezzo un messaggio lo segnala. Succede quando non è in esecuzione nessun gestore di sessione (WirePlumber) che colleghi i flussi. Avvialo, per esempio con `systemctl --user start wireplumber`, oppure scegli ALSA.
- `Stato` mostra anche il carico CPU dell'audio e conta i dropout (buffer underrun). Con un ingresso aperto mostra la latenza di ingresso e il round trip: quello misurato quando `Misura l'andata e ritorno` ha un risultato per questa configurazione, altrimenti i valori del driver.
- I driver spesso dichiarano meno ritardo di quello reale. ASIO4ALL con un'interfaccia USB ne tralascia circa 4 ms, e `Windows Audio (condiviso)` può tralasciarne molto di più. Senza una misura, le take finiscono quindi in ritardo di altrettanto. Misura l'andata e ritorno una volta per driver, dispositivo, frequenza di campionamento e dimensione del buffer, con un cavo o un loopback da un'uscita a un ingresso. Senza loopback niente può misurarla, e si usano i valori del driver.
- ASIO4ALL ricorda la scelta dei dispositivi per ogni programma. Se LYNX SHARE resta muto con ASIO4ALL, fai clic su `Impostazioni del driver...` e attiva lì la tua interfaccia.
- Su un Mac, per registrare da un dispositivo e ascoltare da un altro (per esempio un microfono USB e gli altoparlanti integrati), uniscili in Configurazione MIDI Audio: "+" › "Crea dispositivo aggregato", seleziona entrambi i dispositivi e attiva "Correzione deriva" per quello che non è la sorgente di clock. Poi scegli il dispositivo aggregato come `Dispositivo di uscita` e `Dispositivo di ingresso`. Due dispositivi separati tengono ciascuno il proprio clock e in una ripresa lunga si sfasano, il che può causare clic.
- Cuffie e altoparlanti Bluetooth aggiungono un ritardo proprio, spesso da 100 a 300 ms, che il driver non riporta, e molte cuffie passano a una modalità di bassa qualità mentre il loro microfono è aperto. Registra e suona dal vivo con cuffie a filo o con l'uscita della tua interfaccia; il Bluetooth va bene per riascoltare.
- Puoi elencare i driver e i dispositivi senza aprire la finestra. Vedi `--devices` in [Riga di comando](/wiki/command-line/).

## Se vieni da FL Studio: le sue opzioni del buffer

Le impostazioni audio di FL Studio hanno quattro opzioni del buffer. LYNX SHARE non ne ha nessuna, per questi motivi:

| FL Studio | In LYNX SHARE |
|---|---|
| `Mix in buffer switch` (ASIO) | Sempre attivo: LYNX SHARE mixa dentro il cambio di buffer del driver |
| `Triple buffer` (ASIO) | Usa `Elabora in anticipo (meno CPU con buffer piccoli)` (attivo per impostazione predefinita) o un buffer più grande. Entrambi tengono lontani i clic quando la CPU è quasi al limite |
| `Use hardware buffer` (Primary Sound Driver) | Windows non mixa più DirectSound in hardware da Vista |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` e ASIO funzionano già a 32 bit float. `DirectSound (obsoleto)` resta a 16 bit |

## Correlati

- [Impostazioni](/wiki/settings/)
- [Registrazione](/wiki/recording/)
- [Controller MIDI](/wiki/midi-controllers/)
- [Risoluzione dei problemi](/wiki/troubleshooting/)
- [Consigli sulle prestazioni](/wiki/performance-tips/)
- [Inviare a un'unità esterna](/wiki/hardware-outputs/)
