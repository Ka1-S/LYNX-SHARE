---
source: 8bdc0bcf95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La finestra Registrazione chiede cosa registrare: audio, note e automazione, tutto, oppure audio nell'editor audio](/assets/img/wiki/record-dialog.webp)

Il pulsante di registrazione nel trasporto, o il tasto `R`, attiva la registrazione. La prima volta una finestra chiede cosa vuoi registrare. L'audio va nella [Playlist](/wiki/playlist/) come clip audio. Le note vanno nel pattern corrente. I controlli che muovi diventano automazione.

## Registrare un microfono o uno strumento

1. Apri `Opzioni › Impostazioni audio...` e scegli un dispositivo di ingresso.
2. Apri il [Mixer](/wiki/mixer/) (`F9`) e seleziona un insert vuoto.
3. Clicca il riquadro di ingresso sopra gli slot effetto dell'insert e scegli un ingresso. Le coppie stereo vengono per prime, i canali singoli sono contrassegnati da `(mono)`.
4. Clicca il pulsante di armo della registrazione accanto al riquadro di ingresso, o il punto nella fila di icone sotto la striscia dell'insert.
5. Premi `R` e scegli `Audio, nella Playlist come clip audio`.
6. Premi play se la riproduzione non è partita da sola, e suona.
7. Premi stop. La take è una clip audio nella Playlist.

`Shift+R` esegue i passi da 4 a 6 con un solo tasto: arma l'insert selezionato, registra solo audio e avvia la riproduzione. Premilo di nuovo per fermare.

Un insert armato non ha bisogno di un ingresso. Senza ingresso registra l'audio instradato verso di esso (sample, strumenti, altri insert) nella posizione scelta nel menu del riquadro di ingresso, `Dopo l'EQ` per impostazione predefinita, così puoi fare il bounce di un insert su una clip mentre lo ascolti. Se ha anche un ingresso, la take contiene insieme l'ingresso e l'audio instradato, come in FL Studio.

Quando scegli un ingresso per un insert che registra più di quell'ingresso (vengono registrati anche gli altri canali che gli inviano), LYNX SHARE chiede, come fa FL Studio, se passare a `Solo ingresso esterno`. Rispondi `Sì` per registrare solo l'ingresso su quell'insert.

## Registrazione audio con un clic

`Strumenti › Registrazione audio con un clic` avvia una take in un solo passo, come in FL Studio. Funziona sull'insert del Mixer selezionato. Con il Master o nulla selezionato, prende il primo insert con un ingresso, oppure un insert libero.

| Comando | Cosa fa |
|---|---|
| `Nell'editor/registratore audio Edison` | Mette Edison sull'insert, impostato per registrare quando parte la riproduzione, e avvia la riproduzione. Vedi [Mixer](/wiki/mixer/) |
| `Nella playlist come clip audio` | Passa alla modalità Song, arma l'insert, chiede il suo ingresso se non ne ha, e avvia registrazione e riproduzione. Gli insert già armati registrano così come sono |

## Cosa offre la finestra Registrazione

| Scelta | Cosa fa |
|---|---|
| `Audio, nella Playlist come clip audio` | Arma l'insert del Mixer selezionato e chiede il suo ingresso se non ne ha |
| `Note e automazione` | Registra le note da una tastiera MIDI o dalla tastiera del PC, e i controlli che muovi |
| `Tutto` | Note, automazione e audio dagli insert armati |
| `Audio, nell'editor audio` | Registra l'ingresso in un nuovo editor audio mentre il brano suona |

Spunta `Non chiedere più` per mantenere la scelta. Dopo, clic destro sul pulsante di registrazione per il filtro di registrazione: `Automazione`, `Nota`, `Audio`, `Clip` e `Chiedi cosa registrare all'avvio della registrazione` per riportare la finestra.

## Il riquadro di ingresso di un insert

![Il Mixer con l'insert 3 armato e il suo riquadro di ingresso impostato sugli ingressi 1 e 2](/assets/img/wiki/mixer-input.webp)

| Impostazione | Cosa fa |
|---|---|
| `Sorgente dell'ingresso audio` | L'ingresso del dispositivo che questo insert suona e registra, oppure `(nessuno)` |
| `Registra` | Dove viene prelevata la take: `Solo ingresso esterno`, `Ingresso esterno e del mixer`, `Dopo gli effetti`, `Dopo l'EQ`, `Dopo livello e panning` o `Dopo la traccia` |
| `Registra anche l'ingresso dry come seconda take (LYNX)` | Conserva l'ingresso non elaborato accanto a una take elaborata |
| `Monitora l'ingresso esterno` | `Off`, `Quando armato`, `Auto (quando armato, non durante la riproduzione)` o `On` |
| `Protezione registrazione (non può essere armato)` | Protegge l'insert dall'essere armato per sbaglio |

## Registrare le note

Le note arrivano da una tastiera MIDI, dalla tastiera del PC (`Ctrl+T`) o dalla tastiera touch, e vanno ai canali selezionati nel pattern corrente. Vedi [Controller MIDI](/wiki/midi-controllers/).

- `Unisci note registrate` (`Ctrl+B`) decide tra overdub e sostituzione. Attivo, le nuove note si uniscono a quelle del pattern. Disattivo, le vecchie note di un canale registrato vengono cancellate.
- `Quantizza le note registrate sullo snap globale` è nelle opzioni di registrazione.
- `Inserimento a passi` (`Ctrl+E`) funziona da fermo: ogni nota che suoni entra nel pattern un passo di snap dopo l'altro. Come in FL Studio, `Numpad *` salta un passo (una pausa) e `Numpad /` torna indietro di uno. Tieni premuta una nota e premi `Numpad *` per allungarla di un passo ogni volta. Anche il pedale del sustain salta un passo. Vedi [Step edit](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `Cattura MIDI` (`Ctrl+Shift+Alt+R`) mette nel pattern le note che hai appena suonato, anche se la registrazione era disattivata. Vedi [Catturare ciò che hai appena suonato](#capture-what-you-just-played).
- Il pedale di sustain (CC 64) e il pedale di sostenuto (CC 66) trattengono le note che suoni, e una nota registrata dura finché il pedale non si alza. Un canale Layer passa il pedale ai suoi canali. Con `Il pedale controlla il rilascio delle note` disattivato in `Opzioni › Impostazioni MIDI...`, il pedale arriva invece ai plugin come controller.
- In modalità Song, le note registrate in una clip di pattern più lunga del suo pattern restano dove le hai suonate, e il pattern si allunga. La take non viene ripiegata sulle prime battute del pattern. Con `Le clip di pattern allungate ripetono il loro pattern (LYNX)` attivo, nel loop entrano solo le note suonate sulle battute che avevano già note.

I controlli che muovi durante la registrazione vengono scritti come clip di automazione in modalità Song e come eventi del pattern in modalità Pattern. Vedi [Automazione](/wiki/automation/).

## Opzioni di registrazione

Le opzioni sono in `Opzioni › Registrazione` e nel menu del clic destro del pulsante di registrazione.

| Comando | Tasto | Cosa fa |
|---|---|---|
| `Conteggio` | `Ctrl+P` | Off, 1 battuta, 2 battute o 4 battute di metronomo prima dell'inizio della registrazione. `Ctrl+P` passa tra off e la durata che hai scelto per ultima. La scelta viene conservata alla chiusura del programma; una nuova installazione parte con 1 battuta, come FL Studio |
| `Metronomo` | `Ctrl+M` | Click durante la riproduzione |
| `Attendi la prima nota per iniziare` | `Ctrl+I` | La registrazione aspetta finché non suoni |
| `Registrazione in loop` | nessuno | La registrazione va in loop invece di proseguire |
| `Audio: punch in/out sulla regione del loop` | nessuno | Suona attraverso la regione del loop e conserva solo l'audio al suo interno |
| `Audio: pre-roll` e `post-roll` | nessuno | Off, 1, 2 o 4 battute suonate prima del punch-in e dopo il punch-out |
| `La registrazione avvia la riproduzione` | nessuno | Attivare la registrazione preme anche play |
| `Disarma gli insert quando la registrazione si ferma` | nessuno | Gli insert armati vengono rilasciati dopo ogni take |

`Bassa latenza in registrazione` si trova nel menu del tasto destro del pulsante di registrazione e nel menu dell'insert del Mixer sotto `Registrazione su disco`. È disattivato per impostazione predefinita. Finché un insert con un ingresso è armato, o il suo monitoraggio è su `On`, gli effetti che aggiungono latenza sul suo percorso verso il Master vengono bypassati. Cambia solo ciò che senti: un insert mantiene tutti i suoi effetti quando la take è prelevata dopo di essi, per esempio con `Dopo gli effetti`. Gli effetti tornano quando l'insert viene disarmato.

`Allinea le registrazioni alla latenza audio` (FL Studio: Latency compensation) è nello stesso menu `Registrazione su disco` ed è attivo per impostazione predefinita, come in FL Studio. Sposta ogni take indietro del tempo di andata e ritorno del dispositivo audio, del valore `Regolazione fine (campioni)` delle impostazioni audio e del ritardo di compensazione dei plugin. Disattivalo per tenere le take dove sono state registrate.

`Strumenti › Annulla registrazione` butta via ciò che il passaggio di registrazione corrente ha scritto (le sue note, l'automazione e le take audio) e disattiva la registrazione. La riproduzione continua e gli insert armati restano armati.

## Registrare negli slot delle clip

Nel [Clip-launch layout](/wiki/layouts/), le take possono andare nella griglia di clip invece che nella Playlist, come in Ableton Live.

- Arma una traccia con il suo pulsante di arm nel Session mixer. I suoi slot vuoti mostrano allora un pulsante di registrazione rotondo al posto del quadrato di stop. Fai clic su uno per registrare in quello slot.
- `Registrazione di sessione`, sotto la griglia, registra le tracce armate nella scena selezionata. Mentre le loro clip suonano, vengono aggiunte nuove note (overdub).
- `Durata di registrazione fissa`, nel menu di uno slot vuoto, termina una registrazione in uno slot dopo 1 o più battute, e la clip continua a suonare. `Off` registra finché non fermi.

## Registrazione in loop e take

Con `Registrazione in loop` attivo, la registrazione fa il loop sulla regione del loop in modalità Song, o sul pattern in modalità Pattern. Con l'opzione disattivata, la registrazione prosegue dritta.

Ogni passaggio di una registrazione audio in loop finisce sulla successiva traccia libera della Playlist, e le tracce formano un gruppo. Lo decidono due interruttori nel menu `Registrazione su disco` del Mixer, entrambi attivi di default come in FL Studio: `Raggruppa le take registrate in loop` mette i passaggi successivi nel gruppo del primo, e `Nomina automaticamente le tracce della playlist` dà loro il nome e il colore della traccia del primo passaggio. Valgono mentre `Crea automaticamente la clip audio` è attivo. `Unisci note registrate` decide cosa suona dopo che ti fermi: disattivo mette in mute ogni passaggio, attivo li suona tutti. Clic destro su una traccia del gruppo e scegli `Crea un comp da queste take` per costruire una sola take dai passaggi. `Dopo la registrazione in loop, suona solo l'ultimo passaggio` nelle opzioni di registrazione torna a una traccia sola.

## Click e conteggio

### Il metronomo

Il pulsante del metronomo nella barra degli strumenti (o `Ctrl+M`) fa un click su ogni movimento mentre il brano suona. Il primo movimento di ogni battuta suona due semitoni più in alto.

Clic destro sul pulsante per scegliere il suono: `Hi-hat`, `Tick`, `Bip`, `Cowbell` o `Impulso`. Se FL Studio è installato, vengono usati i suoi sample di click; altrimenti LYNX SHARE riproduce suoni della stessa durata e dello stesso livello. Il volume è `Opzioni › Volume del metronomo`. Il click non fa mai parte di un'esportazione o di un bounce.

Per mandare il click solo alle cuffie, o attraverso un altro insert, apri `Opzioni › Impostazioni audio...` e imposta `Traccia del metronomo` nella sezione Mixer. `---` è il Master.

Nel Clip-launch layout lo stesso menu ha anche `Attiva solo durante la registrazione`.

Per ora non c'è un accento per movimento né suddivisioni.

### Il conteggio

Un conteggio ti dà alcune battute di click prima che parta la registrazione, così senti il tempo.

1. Clicca il pulsante del conteggio, oppure fai clic destro e scegli `1 battuta`, `2 battute` o `4 battute` (o `Off`). `Ctrl+P` passa tra off e l'ultima durata scelta.
2. Premi Registra, poi Play.
3. Il click suona durante il conteggio anche se il metronomo è spento, poi la registrazione parte esattamente sulla battuta successiva. Un conteggio di 1 battuta a 120 BPM in 4/4 sono quattro click e 2 secondi.

La durata del conteggio è esatta al campione, e la take viene posizionata con precisione, quindi l'audio registrato sta sulla griglia.

### L'aiuto del conteggio: suonare un po' in anticipo

Spesso si parte un soffio troppo presto. Con l'aiuto attivo, una nota suonata appena prima del primo movimento viene spostata sul primo movimento, invece di finire prima dell'inizio del brano. Le note suonate durante il conteggio non vengono buttate via.

Clic destro sul pulsante di registrazione e apri `Le note suonate appena prima dell'inizio vanno sull'inizio`:

| Scelta | Una nota fino a questa distanza prima dell'inizio si sposta sull'inizio |
|---|---|
| `Spento (mantieni il tempo reale)` | non si sposta nulla |
| `Nota da 1/32` | una nota da 1/32 |
| `Nota da 1/16` | una nota da 1/16 (predefinito) |
| `Nota da 1/8` | una nota da 1/8 |
| `Nota da 1/4` | una nota da un quarto |

Le note più anticipate restano al loro posto reale. In modalità Song una nota suonata prima dell'inizio del brano viene scartata. In modalità Pattern, una nota più anticipata prende il suo posto nel loop del pattern, come se il pattern avesse suonato prima. Una nota che tieni premuta oltre l'inizio termina alla fine del loop. L'aiuto vale solo per le note, non per l'audio.

## Sentirsi mentre si registra

Il monitoraggio significa sentire l'ingresso (il microfono o la chitarra) dalle casse o dalle cuffie mentre suoni. Usa le cuffie, altrimenti il microfono sentirà le casse.

### Scegli quando sentirlo

Ogni insert del Mixer ha un'impostazione di monitoraggio. Clic destro sul riquadro di ingresso dell'insert nel [Mixer](/wiki/mixer/) e guarda sotto `Monitora l'ingresso esterno`:

| Modalità | Senti l'ingresso |
|---|---|
| `Off` | mai |
| `Quando armato` | finché l'insert è armato. È l'impostazione predefinita per i nuovi insert |
| `Auto (quando armato, non durante la riproduzione)` | quando l'insert è armato e stai registrando o sei fermo, ma non mentre il brano suona senza registrare |
| `On` | sempre |

Il comando `Monitoraggio ingresso on/off (traccia del mixer selezionata)` porta l'insert selezionato tra `On` e la sua modalità precedente. Non ha un tasto predefinito; assegnane uno negli [Shortcut](/wiki/shortcuts/) o eseguilo dalla palette dei comandi. Un suggerimento ti dice la nuova modalità. I progetti salvati prima che `Quando armato` diventasse l'impostazione predefinita mantengono la loro impostazione `Auto`.

Se il Master ha un ingresso e lo ha anche un insert con gli stessi canali, sentiresti l'ingresso due volte. LYNX SHARE ti avvisa quando lo configuri.

### Tieni piccolo il ritardo

Ciò che senti è l'ingresso dopo che è passato dagli effetti dell'insert. Gli effetti che hanno bisogno di tempo per lavorare (alcuni compressori, EQ a fase lineare, plugin con look-ahead) aggiungono un ritardo. Cantare con quel ritardo è difficile.

Attiva `Bassa latenza in registrazione (esclude gli effetti che aggiungono latenza sugli insert armati o monitorati)`. Si trova nel menu del clic destro del pulsante di registrazione e nel menu dell'insert del Mixer sotto `Registrazione su disco`. È disattivato per impostazione predefinita. Quando è attivo:

- Un insert armato, o con monitoraggio `On`, salta gli effetti che aggiungono latenza, così senti il tuo ingresso quasi senza ritardo.
- Un effetto saltato mostra una luce ambra. Passaci sopra il mouse e il suggerimento dice quanti millisecondi aggiunge.
- Gli effetti tornano quando disarmi l'insert.

Questo cambia ciò che senti, non ciò che viene registrato. Se la take è prelevata dopo gli effetti (per esempio `Dopo gli effetti`), la take li contiene ancora.

Abbassa anche la dimensione del buffer in `Opzioni › Impostazioni audio...` il più possibile, compatibilmente con il tuo computer; vedi [Configurazione audio](/wiki/audio-setup/). L'interruttore di bassa latenza di LYNX SHARE è un unico interruttore globale, non un flag per traccia come in FL Studio.

## Punch e registrazione in loop

### Punch in e out: correggere una frase

Il punch ti permette di sostituire una parte di una take senza toccare il resto. Suoni attraverso il brano, e viene conservato solo l'audio dentro una regione.

1. Imposta la regione del loop sulla [Playlist](/wiki/playlist/) sopra la parte da rifare.
2. Nel menu del clic destro del pulsante di registrazione, attiva `Audio: punch in/out sulla regione del loop (la attraversa suonando, mantiene solo la regione)`. Il pulsante punch della barra degli strumenti fa lo stesso.
3. Facoltativo: imposta `Audio: pre-roll (suona prima del punch-in o della posizione di inizio)` e `Audio: post-roll (suona dopo il punch-out, poi si ferma)` su Off, 1, 2 o 4 battute. Il pre-roll ti fa sentire la musica prima di entrare.
4. Arma un insert, poi premi Registra e Play.

Il brano suona fino alla regione. La clip audio che ottieni è esattamente la regione, nemmeno un campione in più, e la registrazione si ferma da sola dopo il post-roll.

I punti di punch sono gli estremi della regione del loop; per ora non ci sono marker di punch separati.

Punch e registrazione in loop funzionano insieme: fai il punch sulla regione del loop e attiva `Registrazione in loop` per avere più tentativi su una frase; vedi [Registrazione in loop e take](#loop-recording-and-takes). Vale anche l'interruttore `Conteggio`; vedi [Click e conteggio](#click-and-count-in).

## Catturare ciò che hai appena suonato

Strimpelli sulla tastiera, suoni qualcosa di bellissimo e ti accorgi che la registrazione era spenta. `Cattura MIDI` lo recupera. LYNX SHARE conserva le note che suoni, così non vanno perse.

Eseguilo dalla voce `Cattura MIDI: le note appena suonate senza registrare nel pattern` del menu del clic destro del pulsante di registrazione, oppure premi `Ctrl+Shift+Alt+R`. Funziona con una tastiera MIDI, la tastiera del PC e la tastiera touch.

### Dove vanno le note

| Layout | Le note vanno a |
|---|---|
| Modalità Pattern e Song | il pattern corrente, dove le hai suonate |
| [Clip-launch layout](/wiki/layouts/) con la griglia di clip visibile | la traccia armata (o la traccia selezionata della griglia se nessuna è armata). Se quella traccia sta suonando una clip, le note vengono aggiunte a quella. Altrimenti una nuova clip parte nello slot della scena selezionata e viene lanciata subito |

Un suggerimento dice quante note sono state catturate, oppure `nothing to capture (play some notes first, without recording)`. Un solo `Ctrl+Z` annulla l'intera cattura.

### Tempo nella griglia di clip

Se il trasporto è fermo quando catturi nella griglia di clip, LYNX SHARE legge il tempo dalla frase che hai suonato, come fa Ableton Live. Servono almeno tre note; con meno, il tempo del progetto resta invariato. In modalità Pattern e Song il tempo non viene mai cambiato.

### Da sapere

- `Cattura automazione` (nello stesso menu) fa lo stesso per i movimenti di manopole e fader che hai appena fatto: diventano automazione.

## Comp della take migliore

Il comping significa costruire un'unica buona esecuzione da più take. Canti una strofa quattro volte, poi tieni la riga migliore di ogni passaggio. LYNX SHARE lo fa con le take lane, e il risultato è una normale traccia audio.

### Mettere le take sulle lane

Registra con `Registrazione in loop` attivo (vedi [Registrazione in loop e take](#loop-recording-and-takes)). Ogni passaggio finisce su una propria traccia della Playlist, e le tracce formano un gruppo. Clic destro su una di esse e scegli `Crea un comp da queste take`.

Sopra il gruppo compare una nuova traccia comp. All'inizio suona l'ultimo passaggio. Le tracce del gruppo diventano take lane, con nomi come `Vocal (take 1)`, `Vocal (take 2)`, e sono in mute: suona solo la traccia comp. Il comando è grigio quando il gruppo non ha audio o ha già un comp.

### Scegliere i pezzi: due modi

Usa quello che ti riesce meglio. Entrambi fanno la stessa cosa.

- **Swipe.** Trascina sul corpo di una clip di una take lane, sulla parte che ti piace. L'intervallo viene mostrato mentre trascini, e passa alla traccia comp quando rilasci. Tieni premuto `Alt` per trascinare senza snap. I bordi della clip e `Ctrl` mantengono le loro funzioni abituali (ridimensionare, copiare).
- **Seleziona, poi invia.** Fai una selezione di tempo sulla Playlist, clic destro sulla take lane e scegli `Invia la selezione temporale al comp`. Il tempo selezionato va al comp, qualunque sia la clip di lane su cui clicchi.

Fare swipe su una parte di una lane dove quella take non ha clip audio cancella il comp in quel punto. Ogni swipe è un passo di annullamento, quindi `Ctrl+Z` rimedia a una scelta sbagliata.

### Giunzioni senza click

Dove il comp passa da una take all'altra, i due pezzi si sovrappongono di 5 ms con un crossfade a potenza costante (i due guadagni seguono un seno e un coseno), così non c'è nessun click. Se una take non ha audio oltre il punto di passaggio, la dissolvenza viene accorciata per starci dentro.

### Ascoltare una take

Ogni take lane ha un piccolo pulsante di ascolto a sinistra della sua riga di traccia. Cliccalo e quella lane suona al posto del comp. Cliccalo di nuovo per tornare indietro. Si può ascoltare una sola lane alla volta, e così non viene salvato nulla.

### Finire

Quando sei soddisfatto, clic destro su una traccia del gruppo e scegli `Unisci il comp (mantiene ciò che suona, rimuove le corsie delle take)`. La traccia comp mantiene le sue clip e le lane spariscono. Fino ad allora puoi cambiare idea.

I pezzi del comp sono normali clip audio, quindi si salvano in `.lynx` e `.flp` come qualsiasi altra clip. Riscrivere le take lane in `.als` non è ancora fatto, quindi un set esportato contiene il comp solo come clip.

## Dove vengono salvate le registrazioni

- Un progetto salvato conserva le sue take in `Audio/Recorded`, accanto al file di progetto.
- Un progetto non salvato registra in `LYNX/Recordings` nella tua cartella Musica.
- Le take sono file WAV alla frequenza di campionamento del dispositivo audio, a 16 bit, 24 bit o 32 bit float. Il formato (`Formato del file`) e i nomi delle take si impostano sotto `Registrazione` in `Opzioni › Impostazioni audio...`.
- `Apri cartella delle registrazioni` è nel menu del clic destro del pulsante di registrazione. `File › Elimina registrazioni inutilizzate e salva...` rimuove le take che il progetto non usa più.

## Da sapere

- Un insert armato senza ingresso non registra nulla. LYNX SHARE te lo dice e indica il riquadro di ingresso.
- La registrazione si rifiuta di partire quando il disco ha meno di 30 secondi di spazio, e avvisa sotto i 10 minuti.
- `Opzioni › Registra l'audio in ingresso` registra i primi due canali di ingresso in un nuovo insert quando nulla è armato.
- Su macOS il sistema chiede l'accesso al microfono la prima volta che registri.
- Se LYNX SHARE si chiude durante la registrazione, al successivo avvio viene offerto di mettere nella Playlist le take recuperate.

## Correlati

- [Configurazione audio](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Automazione](/wiki/automation/)
- [Controller MIDI](/wiki/midi-controllers/)
- [Risoluzione dei problemi](/wiki/troubleshooting/)
- [Suonare un synth hardware](/wiki/hardware-synth/)
- [Consigli sulle prestazioni](/wiki/performance-tips/)
