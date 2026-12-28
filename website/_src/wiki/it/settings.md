---
source: d48e28015d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La pagina Generale della finestra Impostazioni, con le schede delle pagine in alto](/assets/img/wiki/settings-general.webp)

La finestra Impostazioni ha nove pagine: MIDI, Audio, Generale, File, Tema, Progetto e Info nell'ordine di FL Studio, poi le pagine proprie Ableton Link e LYNX extras. Una versione con il Downloader aggiunge la pagina Downloader. Progetto e Info appartengono al progetto aperto e vengono salvate con esso; le altre pagine appartengono al programma. Ogni pagina ha una propria voce in cima al menu `Opzioni`.

## Cambiare un'impostazione

1. Apri il menu `Opzioni` e scegli una pagina, per esempio `Impostazioni generali...`.
2. Clicca un'altra scheda in alto per passare a un'altra pagina.
3. Cambia l'impostazione. Si applica subito, tranne la lingua e il carattere dell'interfaccia, che si applicano al riavvio di LYNX SHARE.
4. Per ricominciare una pagina, fai clic su `Ripristina questa pagina` in basso nella finestra e conferma. `Annulla` la riporta indietro per qualche secondo. Ciò che rende tua la configurazione resta: la lingua e lo stile del layout, i dispositivi audio e MIDI, i collegamenti dei controller e i tuoi preset di tema salvati. Le pagine Progetto, Info e File non hanno il ripristino.

`F10` apre la pagina MIDI e `F11` la pagina Info.

## Audio

`Opzioni › Impostazioni audio...`. Driver, dispositivi, frequenza di campionamento, dimensione del buffer e registrazione. [Configurazione audio](/wiki/audio-setup/) descrive questa pagina. Sotto `Registrazione`, `Formato del file` offre ora anche `WAV a 16 bit (la frequenza di campionamento del dispositivo)`.

## MIDI

![La pagina MIDI: dispositivi di ingresso, dispositivi di uscita con sincronia master e sincronia esterna](/assets/img/wiki/settings-midi.webp)

`Opzioni › Impostazioni MIDI...`

| Impostazione | Cosa fa |
|---|---|
| Dispositivi di ingresso | Ogni dispositivo può essere disattivato, ascoltare un solo canale MIDI e suonare un canale fisso del Channel rack invece di quelli selezionati |
| `Tipo di controller` | Per ogni dispositivo di ingresso: `Rileva automaticamente`, `Controller generico` o un profilo di controller, come Mackie Control. La riga accanto indica la porta che riceve le luci e il display |
| `Controller MPE` | In fondo alla lista dei canali MIDI di un dispositivo. Ogni nota arriva con il proprio bend, timbro e pressione. Un secondo riquadro imposta i canali membro |
| `Aggiorna dispositivi` | Cerca di nuovo i dispositivi e rilegge i tuoi profili di controller |
| `Cartella dei profili controller` | Apre la cartella per i tuoi profili di controller (`*.lynxctl`) |
| `Invia sincronia master` | Invia il clock MIDI con Song Position Pointer, o MIDI Time Code, a un dispositivo di uscita. `Offset (ms)` lo invia più tardi o prima |
| `Invia all notes off` | Invia all notes off al dispositivo all'inizializzazione e dopo un'esportazione |
| `Sincronia a clock esterno` | LYNX SHARE segue il clock MIDI dell'ingresso scelto: tempo, start, continue, stop e posizione |
| `Velocity` | Per le note dai dispositivi MIDI: come suonata, morbida, dura o fissa |
| `Canale della modalità performance` | Le note su questo canale lanciano le clip della Playlist in modalità performance |
| `Salto a marker del brano` | Le note su questo canale spostano il brano a un marker invece di suonare |
| `Pickup (modalità takeover)` | Un controller muove un parametro solo dopo aver raggiunto il suo valore attuale |
| `Il pedale controlla il rilascio delle note` | Attivo per impostazione predefinita: i pedali di sustain e sostenuto trattengono le note. Disattivato, il pedale arriva ai plugin |
| `Usa un controller di gioco` | Un controller da gioco comanda il trasporto e si può collegare come un controller MIDI. Disattivato per impostazione predefinita |
| Collegamenti | I collegamenti ai controller di questo progetto, poi quelli globali, con `Rimuovi collegamento` e `Rimuovi tutti` |

## Generale

`Opzioni › Impostazioni generali...`

| Impostazione | Cosa fa |
|---|---|
| `Stile del layout` | Layout a pattern (predefinito), layout a lancio di clip o layout semplice |
| `Modello predefinito`, `Progetto all'avvio` | Il modello che si apre con `File › Nuovo` e cosa si apre all'avvio: `Progetto vuoto`, `Modello predefinito` o `Ultimo progetto usato`. `File › Salva come modello...` aggiunge i tuoi |
| `Clip di sessione dei set di Live` | Dove vanno le clip di sessione di un set di Live importato: la griglia di clip, o la Playlist dopo l'arrangiamento |
| `Lingua`, `Carattere dell'interfaccia` | Applicati al prossimo avvio. L'elenco dei caratteri mostra ogni carattere nel suo stesso stile |
| `Dimensione dell'interfaccia`, `Spaziatura dei menu` | Scala dell'intera interfaccia, e menu compatti o comodi |
| `Forme d'onda` | Pulito (il colore della clip) o colori spettrali, a scelta con i canali stereo separati |
| `Nomi delle note`, `Tasti neri` | Nomi inglesi, germanici o in solfeggio, con diesis o bemolle |
| `Stile dei plugin` | L'aspetto delle finestre dei plugin integrati: automatico, o uno stile per tutti i plugin |
| `Animazioni`, `Frequenza di animazione` | Le animazioni dell'interfaccia, e quanto spesso si muovono il cursore di riproduzione e gli indicatori |
| `Animazione più lenta quando LYNX SHARE è in secondo piano` | Windows e macOS: mentre un altro programma ha il focus, il cursore di riproduzione e gli indicatori si muovono al massimo 30 volte al secondo (attiva di default; risparmia CPU) |
| `Disegna con la GPU (Direct2D)` | Disattivala se il driver grafico va in crash o lo schermo sfarfalla |
| Avvio | Schermata iniziale, suono di avvio e ricerca di nuovi plugin in background a ogni avvio |
| Modifica | Tastiera del PC come pianoforte, mantenere aperti gli editor dei canali, ricordare il tempo di ricerca, mettere in loop le clip di pattern allungate |
| `Separa tutti i nuovi plugin` | Attivo: la finestra di un plugin che aggiungi si apre separata, sopra i pannelli. Disattivato (predefinito): si apre agganciata nella finestra principale |
| `Pittura monofonica nel piano roll` | Attivo: lo strumento Paint sostituisce le note sotto ogni nuova nota, e Shift dipinge sopra di esse. Disattivato: il contrario |
| `Seleziona automaticamente i moduli collegati` | Dare il focus alla finestra di un plugin seleziona la sua traccia del Mixer. Attivo per impostazione predefinita |
| `Disattiva per impostazione predefinita la priorità della tastiera di digitazione` | Per i plugin che aggiungi da quel momento. Disattivato per impostazione predefinita |
| `Livelli massimi di annullamento` | Da 25 a 1000 |
| `Gestisci messaggi` | Sotto `Suggerimenti e avvisi`. I messaggi spuntati vengono mostrati. Togli la spunta a uno per saltare la sua domanda |
| Backup | Ogni quanto viene salvata una copia di backup, quante se ne conservano per progetto, e `Apri cartella dei backup`. `Chiedi nome e posizione quando salvi un nuovo progetto (la finestra Salva con nome di FL)` riattiva la finestra Salva come dopo `Non mostrare più` |
| `Esegui i plugin in un processo separato` | Un plugin che va in crash non trascina giù LYNX SHARE. Disattivato per impostazione predefinita |
| `Sostituisci i plugin mancanti con equivalenti LYNX SHARE` | Attivo per impostazione predefinita. Quando un progetto usa un plugin di terze parti che non è installato, si carica il sostituto di LYNX SHARE con impostazioni corrispondenti dove ne ha uno. Il progetto conserva il plugin originale e lo usa di nuovo una volta installato |
| `Limita il numero di editor di plugin aperti` | Restano aperte al massimo 25 finestre di editor di plugin. Attivo per impostazione predefinita |
| `Report di crash` | Chiedi dopo un crash o un blocco (predefinito), invia sempre o non inviare mai |
| `Cerca aggiornamenti automaticamente` | La ricerca di aggiornamenti all'avvio, con `Cerca ora`. Quando l'ultima ricerca automatica è fallita, una riga sotto dice quando e perché |
| `Modalità offline (nessuna connessione di rete)` | Nessuna ricerca di aggiornamenti, invio di rapporti di arresto anomalo, download di modelli o sessione live, dal momento in cui lo attivi e a ogni avvio. Il titolo della finestra dice `(offline)`, e i link web vengono copiati invece di aprire il browser. `LYNX_OFFLINE=1` o `--offline` lo attivano per un'esecuzione |

## Tema

`Opzioni › Tema (colori, sfondo)...`

| Impostazione | Cosa fa |
|---|---|
| Riquadro del tema | Sceglie un preset. `Importa...` ed `Esporta...` leggono e scrivono file `.lynxtheme`, `Salva preset...` conserva il tema corrente, `Tema predefinito` rimette il tema predefinito |
| `Colore principale`, `Sfondo`, `Area di lavoro` | I tre colori di un tema. Il colore dell'area di lavoro può seguire automaticamente lo sfondo |
| Immagine dell'area di lavoro | Un PNG, JPEG o GIF dietro le finestre, con `Adattamento immagine`, `Opacità dell'immagine` e `Scurisci l'immagine` |
| Suono di avvio | Un tuo suono di 30 secondi o meno, oppure quello di LYNX SHARE (`Suono predefinito`) |

## File

`Opzioni › Impostazioni dei file (cartelle di ricerca)...`

| Impostazione | Cosa fa |
|---|---|
| Cartelle di ricerca per i sample mancanti | La finestra File mancanti cerca da sola in queste cartelle e nelle loro sottocartelle |
| Cartelle del Browser | Mostrate nell'elenco cartelle del Browser, e cercate anche per i sample mancanti |
| Cartelle dei plugin | Scansionate in cerca di plugin da `Opzioni › Cerca plugin` |

## LYNX extras

`Opzioni › Extra di LYNX...`. Le aggiunte proprie di LYNX SHARE in un solo posto. Alcune che cambiano solo l'aspetto sono attive per impostazione predefinita, e così poche piccole aggiunte: i file MIDI trascinati sulla Playlist diventano clip di pattern, la maniglia del guadagno della clip resta in vista, i nuovi progetti del layout a lancio di clip hanno una traccia del mixer per ogni traccia, l'elenco Recenti e una riga per plugin negli elenchi dei plugin, l'anteprima MIDI, il completamento con Tab e i Download recenti nel Browser, e, nel layout a lancio di clip, l'audio rilasciato segue il tempo. Due di quelle attive cambiano il suono: le clip di pattern allungate ripetono il loro pattern e, nel layout semplice, un loop trascinato prende il tempo e la tonalità trovati nel suo audio. Le altre sono disattivate. **FL-exact** disattiva tutti gli extra tranne due che ha anche FL Studio: Esc che chiude la finestra attiva e la schermata iniziale. **Recommended** rimette ognuno al suo valore predefinito. Ogni interruttore è la stessa impostazione del menu o della pagina che la sua riga nomina, e la riga di ognuno attivo per impostazione predefinita lo dice.

| Impostazione | Cosa fa |
|---|---|
| `Misuratore di loudness accanto al Master (LYNX)` | Loudness a breve termine e integrata (LUFS) e true peak del Master, con un pulsante Reset |
| `Mostra solo gli insert usati` | Nasconde gli insert del Mixer che nessuno usa |
| `Mantieni i collegamenti agli insert eliminati, in grigio (LYNX)` | Eliminare un insert mantiene i collegamenti che andavano in esso, così si possono ricollegare |
| `I gruppi del Mixer seguono la Playlist (LYNX)` | I gruppi del Mixer rispecchiano i gruppi di tracce della Playlist |
| `Corsie di automazione` | L'automazione può stare in corsie sotto una traccia della Playlist |
| `Righello: battute del brano (LYNX)` | Il righello del Piano roll mostra i numeri di battuta del punto del brano in cui suona il pattern |
| `Mostra il valore di un controllo accanto al mouse al passaggio (LYNX)` | Il valore compare accanto al cursore, non solo nella barra dei suggerimenti |
| `Dopo la registrazione in loop, suona solo l'ultimo passaggio` | I passaggi precedenti restano sotto, silenziati |
| `W mostra o nasconde la finestra del dispositivo selezionato` | Un tasto per la Device view |
| `Selezionare un dispositivo seleziona il suo insert nel Mixer` | Il Mixer segue il dispositivo scelto nella Device view |
| `Usa un controller di gioco` | Lo stesso interruttore della pagina MIDI |
| `Trascinare l'intestazione di una traccia la sposta (LYNX)` | Attivo. Un semplice trascinamento sull'intestazione di una traccia della Playlist sposta la traccia. Disattivato, lo fa solo `Alt`+trascina, come in FL Studio |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | Attivo. I file audio o MIDI copiati nel tuo file manager vengono incollati dove li metterebbe un rilascio: nella Playlist, nel Channel rack o nel Browser |
| `Trascina uno slot effetto su un altro insert per copiarlo (LYNX)` | Attivo. Il nome di uno slot trascinato fuori dal pannello degli effetti su una striscia copia l'effetto con le sue impostazioni |
| `Salva con nome e Salva in una nuova cartella di progetto usano la finestra Salva con nome (LYNX)` | Disattivato. Per un progetto già salvato, Salva come usa la finestra Salva come invece della finestra di dialogo dei file |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | Attivo. Con più canali selezionati nel Channel rack, la manopola si muove su ciascuno di essi |
| `Manopole e interruttori di mute di un canale selezionato cambiano tutti i canali selezionati (LYNX)` | Disattivato. Lo stesso senza `Shift`, anche per un ripristino e per l'interruttore di mute, come nel mixer di Ableton Live |
| `Download recenti nel Browser (LYNX)` | Attivo. Il Browser elenca i file audio che arrivano nella tua cartella Download, ognuno con un pulsante `Analizza`, e un avviso propone di analizzarne uno nuovo. Vedi [Browser](/wiki/browser/#recent-downloads) |
| `L'audio trascinato nel layout Clip-launch segue il tempo` | Attivo. L'audio rilasciato nel layout a lancio di clip viene adattato al tempo del progetto (Auto-warp), nello stesso passo di annullamento del rilascio |
| `L'audio trascinato nella Playlist segue il tempo (layout Pattern, LYNX)` | Disattivato. Lo stesso nel layout a pattern, dove FL Studio lascia una clip rilasciata così com'è |

## Progetto

![La pagina Progetto: impostazioni di tempo, groove e intonazione, timebase e opzioni della Playlist](/assets/img/wiki/settings-project.webp)

`Opzioni › Impostazioni del progetto (tempo, indicazione di tempo)...`

| Impostazione | Cosa fa |
|---|---|
| `Impostazioni di tempo` | Divisione del tempo (beat per battuta, step per beat) o un'indicazione di tempo tradizionale (numeratore e denominatore) |
| `Tempo`, `Beat per battuta` | Il tempo del progetto e i beat in una battuta |
| `Swing`, `Intonazione master` | La quantità di swing globale e l'intonazione master in centesimi |
| `Dissolvenze incrociate automatiche` | Le clip audio sovrapposte su una traccia fanno una dissolvenza incrociata sulla sovrapposizione |
| `Fade predefinito`, `Crossfade predefinito` | Sotto `Fade e crossfade delle clip`: la durata e la forma delle dissolvenze che LYNX SHARE aggiunge (5 ms, curva a S o lineare) e delle sue dissolvenze incrociate (10 ms, curva a S o a potenza costante). Sono impostazioni tue, non del progetto |
| `Le clip audio importate e trascinate ricevono un fade in e un fade out (LYNX)`, `Le clip audio registrate ricevono un fade in e un fade out (LYNX)`, `Un taglio dà a entrambi i pezzi un fade nel punto del taglio (LYNX)` | Disattivati per impostazione predefinita, perché FL Studio non ne ha nessuno. Sono anche in LYNX extras |
| `Crossfade su un taglio` | Nessuna dissolvenza incrociata, oppure una a sinistra del taglio, a destra o centrata su di esso |
| `Quelli di FL (nessun fade)` | Disattiva tutti gli interruttori e ripristina durate e forme |
| `Dissolvenza del comp` | La durata della dissolvenza incrociata usata quando si fa il comp delle take, in millisecondi |
| `Riproduci le note troncate nelle clip` | Una nota che inizia prima di una clip di pattern suona dall'inizio della clip |
| `Declick rapido per i gruppi di taglio` | Rampa più veloce quando i gruppi di taglio tagliano le note |
| `Legge di panoramica` | Circolare (centro a 0 dB, +3 dB sul lato verso cui si fa il pan) o Triangolare (il lato più forte mantiene il suo livello). Per gli insert del Mixer e i canali Sampler |

## Customize

La finestra `Personalizza` non è una pagina delle Impostazioni. Fai clic destro sulla barra degli strumenti e scegli `Personalizza barra degli strumenti...`, oppure fai clic destro sull'intestazione di una traccia della Playlist e scegli `Elementi dell'intestazione traccia...`.

| Scheda | Cosa fa |
|---|---|
| `Barra degli strumenti` | Quali pannelli della barra degli strumenti compaiono, il loro ordine e la loro larghezza, e i tuoi preset della barra |
| `Azioni fissate` | I comandi che hai fissato alla barra degli strumenti dalla palette dei comandi |
| `Intestazione traccia` | I controlli mostrati dalle intestazioni collegate delle tracce della Playlist, e il volume come fader o come manopola |
| `Menu` | Scegli un menu principale o un menu contestuale, poi nascondi, sposta o colora le sue voci e aggiungi separatori. `Ripristina questo menu` e `Ripristina tutti i menu` tornano indietro. Una voce nascosta funziona ancora dalla palette dei comandi e con la sua scorciatoia |

## Info

`Opzioni › Informazioni sul progetto...`. Titolo, autore, genere, link web e commenti del progetto, e `Mostra questa pagina all'apertura del progetto`. In fondo compaiono la data di creazione del progetto e il tempo di lavoro.

## Dove LYNX conserva le cache

LYNX SHARE conserva del lavoro su disco, così la riproduzione o l'apertura successiva è più rapida. Questi file si possono eliminare in qualsiasi momento. Vengono ricreati quando servono e nessun progetto dipende da loro, tranne un caso indicato più sotto.

| Cosa | Dove | Dimensione |
|---|---|---|
| Copie allungate dei sample (create quando cambi tempo o intonazione) | Una cartella chiamata `LYNX-cache` nella cartella temporanea del sistema | Ridotta a 3/4 di 1 GB quando supera 1 GB, partendo dalle più vecchie |
| Copie decodificate dei sample che non sono WAV, per una riproduzione veloce | La stessa cartella `LYNX-cache` | Ridotta a 3/4 di 2 GB quando supera 2 GB, partendo dalle più vecchie |
| Immagini delle forme d'onda (`wavecache`) | Cartella cache di LYNX SHARE (sotto) | Al massimo 600 file; i più vecchi vanno via per primi |
| Immagini dei plugin per l'elenco dei plugin (`plugin-thumbs`) | Cartella cache di LYNX SHARE | Piccola |
| Audio estratto da un video, M4A / AAC decodificati in WAV e beep ADR (`video-audio`, `adr`) | Cartella cache di LYNX SHARE | Nessun limite |

La cartella cache di LYNX SHARE è `~/.cache/LYNX` su Linux (o sotto `$XDG_CACHE_HOME`), `~/Library/Caches/LYNX` su macOS e la cartella delle impostazioni `LYNX` su Windows (`%APPDATA%\LYNX`).

La riduzione parte una volta per sessione, in background. Vengono eliminati anche i file temporanei rimasti nella cache degli allungamenti con più di un'ora.

Attenzione a un caso: quando mandi l'audio di un video alla Playlist, il progetto punta al WAV estratto in `video-audio`. Non svuotare quella cartella finché un progetto la usa. `File › Raccogli tutto e salva` copia questi file nel progetto.

## Pulire un progetto

Questi comandi eliminano file di un progetto e chiedono prima conferma:

| Comando | Cosa fa |
|---|---|
| `File › Elimina registrazioni inutilizzate e salva...` | Elimina le take di questo progetto nella sua cartella `Audio/Recorded` che nessun canale o clip usa, poi salva. Vanno nel cestino quando il sistema ne ha uno. Salva prima il progetto. Quando chiudi un progetto con take che non userà, LYNX SHARE fa la stessa domanda |
| `Strumenti › Macro › Elimina le clip audio inutilizzate` | Rimuove le clip audio che non sono posizionate su nessuna traccia della Playlist |
| `File › Raccogli tutto e salva` | Copia nel progetto i file che stanno fuori dalla sua cartella, e salva |

I backup e i salvataggi automatici sono nella cartella `autosave` della cartella delle impostazioni. LYNX SHARE li ruota da solo.

Se un salvataggio viene interrotto, accanto al progetto può restare un file nascosto chiamato come `.<project>_temp<letters>.lynx`. È una copia parziale. Se il progetto si apre normalmente, puoi eliminarlo.

## Da sapere

- La timebase è fissa a 960 tick per semiminima. I progetti di FL Studio vengono convertiti a essa.
- I cambi di indicazione di tempo lungo il brano non sono nella pagina Progetto. Aggiungi un marker di indicazione di tempo sul righello della Playlist.
- `Esegui i plugin in un processo separato` si applica ai plugin aperti da quel momento in poi. Riapri il progetto per spostare gli altri.
- Le impostazioni degli aggiornamenti mancano nella versione del Microsoft Store, perché è lo Store ad aggiornarla.
- Le scorciatoie sono in `Opzioni › Gestisci scorciatoie...`, non in una pagina delle Impostazioni.
- Alcuni interruttori sono nei menu, non in questa finestra. `Bassa latenza in registrazione` è nel menu delle opzioni di registrazione accanto al pulsante di registrazione e nel menu `Registrazione su disco` del Mixer. `Stile della tastiera` è nel menu View del Piano roll.
- Il database dei plugin è una cartella, `Database dei plugin`, nella cartella `LYNX` dei tuoi documenti. Puoi organizzarla nel file manager.

## Correlati

- [Configurazione audio](/wiki/audio-setup/)
- [Controller MIDI](/wiki/midi-controllers/)
- [Scorciatoie](/wiki/shortcuts/)
- [Plugin](/wiki/plugins/)
- [Layout](/wiki/layouts/)
