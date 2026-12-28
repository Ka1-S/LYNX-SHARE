---
source: 3ad8dcecb3
---
![La finestra Gestisci scorciatoie: un elenco di azioni con ricerca e i tasti di ciascuna](/assets/img/wiki/shortcuts.webp)

Questi sono i tasti predefiniti nella 0.1.33 alpha. `Aiuto › Scorciatoie` (`F1`) mostra l'elenco delle scorciatoie dentro l'app. `Opzioni › Gestisci scorciatoie...` apre l'editor mostrato nell'immagine, dove le cambi.

> Su macOS l'app mostra i tasti con i nomi del Mac: Ctrl appare come ⌘ e Alt come ⌥, nei menu come nei suggerimenti, nei tooltip e nelle caselle di ricerca. Un testo che nomina una scorciatoia mostra i tasti che hai impostato tu.

## Cambiare una scorciatoia

1. Scegli `Opzioni › Gestisci scorciatoie...`.
2. Scrivi un'azione o un tasto, come `Ctrl+L`, nella casella di ricerca. L'elenco accanto limita la ricerca a un solo ambito, e `Solo modificate` mostra quelle che hai cambiato.
3. Fai clic sull'azione.
4. Fai clic su `Cambia` per sostituirne i tasti, o su `Nuova scorciatoia` per dargliene una seconda, poi premi i nuovi tasti. `Esc` annulla.
5. Se i tasti sono già usati nello stesso ambito, un messaggio indica l'altra azione e ti permette di spostarli.

`Rimuovi` cancella i tasti dell'azione. `Ripristina predefiniti` ripristina un'azione e `Ripristina tutto...` le ripristina tutte. Le tue modifiche vengono salvate in `keys.json` nella cartella delle impostazioni (`%APPDATA%\LYNX` su Windows, `~/Library/Application Support/LYNX` su macOS, `~/.config/LYNX` su Linux). `Apri keys.json` apre quel file.

## I tasti che tiene il tuo sistema

LYNX SHARE lascia al sistema i tasti di macOS, GNOME e KDE Plasma. Dove il sistema prende uno dei tasti di FL Studio, l'azione ne riceve un altro, quello di FL Studio per Mac quando ne ha uno suo. Windows mantiene tutti i tasti di FL Studio. I tasti che imposti tu restano tuoi, e `Gestisci scorciatoie` avvisa prima che tu dia a un'azione un tasto che il sistema tiene per sé.

| Sistema | Cosa cambia |
|---|---|
| macOS | Quantizzazione rapida `⌥⌘Q` (Piano Roll e Playlist), Ferma il suono `⇧⌘H`, Riproduci o pausa `⇧⌘Space`, Cronologia annullamenti `⌥⇧⌘H`, Esporta › Master `⌥⇧⌘M`. Il metronomo e l'Importa MIDI del Piano Roll non hanno un tasto. `⌘Q`, `⌘H`, `⌘M`, `⌘W`, `⌘Space` e `⌃⌘F` fanno quello che fa macOS |
| GNOME | Browser `Shift+Alt+F8`, Tastiera touch `Shift+Alt+F7`. Cattura MIDI non ha un tasto |
| KDE Plasma | `Ctrl+Shift+F4` (prossimo pattern vuoto, senza dare un nome), `Ctrl+Shift+F12` (chiude tutte le finestre tranne quella con il focus) e `Ctrl+Shift+Alt+L` (vista di dettaglio) sostituiscono `Ctrl+F4`, `Ctrl+F12` e `Ctrl+Alt+L` |

## Trasporto e registrazione

| Tasto | Cosa fa |
|---|---|
| `Space` | Riproduce, oppure ferma e torna al punto da cui è partita la riproduzione |
| `Ctrl+Space` | Riproduce o mette in pausa |
| `Shift+Space` | Riproduce, oppure ferma all'inizio del brano o del pattern |
| `L`, `Ctrl+L` | Passa dalla modalità Pattern alla modalità Brano e viceversa (Ctrl+L come in FL Studio; Channel Rack, Piano Roll e Mixer usano Ctrl+L per un loro comando) |
| `R` | Registrazione attiva o disattiva |
| `Shift+R` | Registra subito l'audio: arma l'insert selezionato e registra |
| `Ctrl+M` | Metronomo attivo o disattivo |
| `Ctrl+P` | Conteggio prima della registrazione attivo o disattivo |
| `Ctrl+I` | La registrazione aspetta la prima nota, attivo o disattivo |
| `Ctrl+B` | Unisci note registrate attivo o disattivo |
| `Ctrl+E` | Inserimento a passi attivo o disattivo |
| `Numpad *` / `Numpad /` | Inserimento a passi: salta un passo (una pausa, o una nota tenuta più lunga) / torna indietro di un passo |
| `Ctrl+H` | Ferma il suono (all notes off) |
| `Ctrl+T` | Tastiera del PC come pianoforte attiva o disattiva |
| `Alt+Numpad *` / `Alt+Numpad /` | Salta al marker del brano successivo o precedente |

Alcuni di questi tasti fanno altro dentro un editor che ha il focus. Nel Piano Roll, `Ctrl+M` importa un file MIDI e `Ctrl+B` duplica. Nella Playlist, `Ctrl+P` è la modalità performance.

## File e modifica

| Tasto | Cosa fa |
|---|---|
| `Ctrl+N` | Salva nuova versione nel layout Pattern (come in FL Studio); Nuovo progetto nei layout Clip-launch e Simple |
| `Ctrl+O` | Apri progetto |
| `Ctrl+S` | Salva |
| `Ctrl+Shift+S` | Salva come |
| `Ctrl+Alt+S` | Salva nuova versione (ogni layout) |
| `Ctrl+R` | Esporta audio |
| `Ctrl+Shift+R` | Esporta un file MP3 |
| `Ctrl+Shift+M` | Esporta un file MIDI |
| `Ctrl+Z` | Annulla. Premuto di nuovo, ripete quel passaggio |
| `Ctrl+Alt+Z` | Annulla all'indietro, passaggio dopo passaggio |
| `Ctrl+Y` o `Ctrl+Shift+Z` | Ripeti |
| `Ctrl+Alt+H` | Cronologia annullamenti |
| `Ctrl+F` | Cerca nel Browser |
| `Alt+F4` | Esci, chiedendo prima di salvare le modifiche (il Close FL Studio di FL Studio). In una finestra di plugin o di strumento chiude quella finestra |

## Finestre

| Tasto | Cosa fa |
|---|---|
| `F5` | Playlist |
| `F6` | Channel Rack |
| `F7` | Piano Roll |
| `F9` | Mixer |
| `Alt+F8` | Browser |
| `F8` | Selettore plugin |
| `Shift+F8` | Database dei plugin (nel Browser) |
| `Enter` | Ingrandisce o ripristina la Playlist |
| `F10` | Impostazioni MIDI |
| `F11` | Informazioni sul progetto |
| `F12` | Chiude tutte le finestre (plugin, impostazioni del canale, strumenti) |
| `Alt+F12` | Chiude tutte le finestre dei plugin |
| `Ctrl+F12` | Chiude tutte le finestre tranne quella con il focus |
| `Alt+F7` | Tastiera touch |
| `Ctrl+F5` | Tempo tapper |
| `F1` | Elenco delle scorciatoie |
| `Shift+F1` | Tieni premuto per leggere il suggerimento completo del controllo sotto il mouse. Al rilascio non cambia nulla |

## Clip View e Device View

Questi tasti funzionano solo nel flusso a lancio di clip.

| Tasto | Cosa fa |
|---|---|
| `Ctrl+Alt+L` | Mostra o nasconde la vista di dettaglio |
| `Ctrl+Alt+3` | Clip View |
| `Ctrl+Alt+4` | Device View |
| `Shift+Tab` | Passa tra Clip View e Device View |
| `Left` / `Right` | Device View: seleziona il dispositivo precedente, successivo |
| `Del` or `Backspace` | Device View: elimina l'effetto selezionato |

## Pattern

| Tasto | Cosa fa |
|---|---|
| `Numpad +` / `Numpad -` | Pattern successivo, precedente |
| `Numpad 1` a `Numpad 9` | Seleziona il pattern da 1 a 9 |
| `F4` | Prossimo pattern vuoto, e gli dà un nome |
| `Ctrl+F4` | Prossimo pattern vuoto, senza dare un nome |
| `Shift+F4` | Primo pattern vuoto, e gli dà un nome |
| `F2` | Rinomina e colora il pattern |
| `Ctrl+Shift+C` | Clona il pattern |
| `Ctrl+Shift+Ins` | Inserisce un pattern vuoto prima di quello corrente |
| `Ctrl+Shift+Del` | Elimina il pattern |
| `Ctrl+Shift+Up` / `Ctrl+Shift+Down` | Sposta il pattern su, giù |

## Channel Rack

| Tasto | Cosa fa |
|---|---|
| `Up` / `Down` | Seleziona il canale sopra, sotto |
| `Shift+Up` / `Shift+Down` | Estende la selezione |
| `Alt+Up` / `Alt+Down` | Sposta i canali selezionati |
| `Ctrl+A` | Seleziona tutti i canali |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Taglia, copia, incolla gli step dei canali selezionati |
| `Ctrl+Shift+Left` / `Ctrl+Shift+Right` | Ruota gli step a sinistra, a destra |
| `Alt+C` | Clona i canali selezionati |
| `Alt+Del` | Elimina i canali selezionati |
| `Alt+G` | Raggruppa i canali selezionati |
| `Ctrl+L` | Instrada a una traccia mixer libera (i canali selezionati ricevono insert del Mixer liberi) |
| `Ctrl+K` | Corsie del grafico degli step attive o disattive |
| `1` a `0` | Silenzia o riattiva i canali da 1 a 10 |
| `Ctrl+1` a `Ctrl+0` | Mette in solo i canali da 1 a 10 |

## Piano Roll

| Tasto | Cosa fa |
|---|---|
| `P` `B` `N` `D` `T` `C` `E` `Z` `Y` | Matita, Pennello, Pennello batteria, Gomma, Mute, Taglierino, Lazo, Zoom, Ascolta |
| `S` | Note slide attive o disattive (nuove note) |
| `G` / `K` | Canale precedente, successivo |
| `H` / `J` | Canale precedente, successivo con note |
| `Ctrl+A` | Seleziona tutto |
| `Ctrl+D` o `Esc` | Deseleziona |
| `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copia, taglia, incolla |
| `Ctrl+B` | Duplica |
| `Del` | Elimina la selezione |
| `Shift+Up` / `Shift+Down` | Sposta la selezione di un semitono |
| `Ctrl+Up` / `Ctrl+Down` | Sposta la selezione di un'ottava |
| `Shift+Left` / `Shift+Right` | Sposta la selezione di uno step della griglia |
| `Up` / `Down` / `Left` / `Right` | Scorre la vista. Con l'extra di LYNX `Le frecce spostano la selezione senza Maiusc (LYNX)`, e nei layout Clip-launch e Simple, spostano la selezione |
| `Ctrl+Shift+Left` / `Ctrl+Shift+Right` | Ruota le note all'interno della battuta |
| `Backspace` | Snap disattivato o attivato |
| `Ctrl+Q` | Quantizzazione rapida (inizi e durate). `⌥⌘Q` su macOS |
| `Shift+Q` | Quantizza gli inizi |
| `Ctrl+U` | Spezza sulla griglia |
| `Ctrl+G` | Unisci note adiacenti |
| `Ctrl+L` | Legato |
| `Shift+D` | Scarta le durate: le note perdono la durata (note a step di FL, disegnate come pillole) |
| `Ctrl+P` | Porta attiva o disattiva per la selezione |
| `Alt+M` / `Shift+Alt+M` | Silenzia, riattiva la selezione |
| `Alt+V` | Note fantasma attive o disattive |
| `Shift+I` | Inverte la selezione |
| `Shift+G` / `Alt+G` | Raggruppa, separa le note selezionate |
| `Alt+C` | Colora le note selezionate con il colore della nota |
| `Shift+C` | Seleziona le note dello stesso colore |
| `Shift+N` | Timbro accordo: nessuno (note singole) |
| `Ctrl+Ins` / `Ctrl+Del` | Inserisce, elimina spazio (la selezione temporale) |
| `Ctrl+M` | Importa un file MIDI |
| `Ctrl+Shift+M` | Esporta come file MIDI |
| `PageUp` / `PageDown` | Ingrandisce, riduce con lo zoom |
| `Shift+1` / `Shift+2` / `Shift+3` | Zoom su 1, 4, 16 battute |
| `Shift+4` | Zoom per mostrare tutto |
| `Shift+5` | Zoom sulla selezione |
| `Shift+0` | Centra la vista sul cursore di riproduzione |

### Strumenti per le note

Ogni tasto apre la finestra di uno strumento per le note nel Piano Roll.

| Tasto | Cosa fa |
|---|---|
| `Alt+A` | Arpeggia |
| `Alt+S` | Strum |
| `Alt+Y` | Capovolgi |
| `Alt+R` | Randomizza |
| `Alt+X` | Scala i livelli |
| `Alt+K` | Limita a un intervallo |
| `Alt+Q` | Quantizza |
| `Alt+U` | Spezza |
| `Alt+F` | Flam |
| `Alt+W` | Claw machine |
| `Alt+O` | LFO |
| `Alt+L` | Articola |
| `Alt+E` | Riff machine |
| `Alt+P` | Genera progressione di accordi |
| `Ctrl+Alt+Y` | Esegue di nuovo l'ultimo script |

## Playlist

| Tasto | Cosa fa |
|---|---|
| `P` `B` `D` `T` `C` `E` `Z` `Y` `S` | Matita, Pennello, Gomma, Mute, Taglierino, Lazo, Zoom, Ascolta, Slip |
| `Ctrl+A` | Seleziona tutto |
| `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copia, taglia, incolla |
| `Ctrl+B` | Duplica |
| `Del` | Elimina le clip selezionate |
| `Shift+Del` | Elimina le clip selezionate e chiude gli spazi |
| `Shift+Left` / `Shift+Right` | Sposta le clip selezionate di uno step di snap a sinistra, a destra |
| `Shift+Up` / `Shift+Down` | Sposta le clip selezionate di una traccia in su, in giù |
| `Up` / `Down` | Scorre la vista di una traccia in su, in giù |
| `Alt+Up` / `Alt+Down` | Sposta le tracce selezionate in su, in giù (scorre la vista se nessuna traccia è selezionata) |
| `Alt+Left` / `Alt+Right` | Sposta le clip selezionate a sinistra, a destra di un passo fine, senza snap. `Shift+Alt` fa lo stesso |
| `Ctrl+D` | Deseleziona clip e tempo |
| `Shift+I` | Inverte la selezione |
| `Shift+C` | Seleziona le clip della sorgente selezionata |
| `Shift+S` | Modifica ripple attiva o disattiva |
| `Backspace` | Snap disattivato o attivato |
| `Alt+M` / `Shift+Alt+M` | Silenzia, riattiva le clip selezionate |
| `Shift+M` | Stretch dell'audio quando si ridimensionano le clip audio, attivo o disattivo |
| `Ctrl+Shift+V` | Rende uniche le clip selezionate |
| `Ctrl+G` | Unisce le clip di pattern |
| `Ctrl+Shift+G` | Unisce le clip di pattern simili |
| `Ctrl+Alt+G` | Unisce le clip di automazione |
| `Ctrl+Shift+B` | Clona le tracce della Playlist selezionate |
| `Ctrl+Q` | Quantizza gli inizi delle clip. `⌥⌘Q` su macOS |
| `7` / `8` | Abbassa, alza di un semitono le clip audio selezionate |
| `9` | Reverse delle clip audio selezionate |
| `Ctrl+Ins` / `Ctrl+Del` | Inserisce, rimuove la durata della selezione temporale su tutte le tracce |
| `Ctrl+Alt+Ins` | Taglia le clip e inserisce spazio |
| `Ins` | Taglia la clip sotto il mouse alla linea di griglia più vicina |
| `Ctrl+Alt+Home` | Ridimensionamento delle clip da sinistra, attivo o disattivo |
| `Ctrl+Left` / `Ctrl+Right` | Seleziona il tempo precedente, successivo |
| `Ctrl+Enter` | Seleziona il tempo attorno alla selezione |
| `Alt+T` | Aggiunge un marker temporale |
| `Ctrl+T` | Aggiunge un marker automaticamente |
| `Shift+Alt+T` | Aggiunge un cambio di indicazione di tempo |
| `Shift+T` | Piazza il marker di loop |
| `Ctrl+Alt+C` | Consolida la selezione della Playlist |
| `Ctrl+P` | Modalità performance attiva o disattiva |
| `PageUp` / `PageDown` | Ingrandisce, riduce con lo zoom |
| `Shift+1` / `Shift+2` / `Shift+3` | Zoom su 1, 4, 16 battute |
| `Shift+4` | Zoom per mostrare tutto |
| `Shift+5` | Zoom sulla selezione |
| `Shift+0` | Centra la vista sul cursore di riproduzione |

## Mixer

| Tasto | Cosa fa |
|---|---|
| `Alt+Left` / `Alt+Right` | Sposta gli insert selezionati a sinistra, a destra |
| `F2` | Rinomina e colora l'insert selezionato |
| `S` | Mette in solo gli insert selezionati |
| `Alt+S` | Mette in solo gli insert selezionati con gli insert che li alimentano |
| `Ctrl+L` | Instrada i canali selezionati su questa traccia (l'insert selezionato) |
| `Ctrl+Shift+L` | Instrada i canali selezionati a partire da questa traccia (l'insert selezionato) |
| `Alt+L` | Seleziona i canali collegati all'insert selezionato |
| `Del` | Elimina gli insert selezionati. LYNX SHARE chiede prima conferma |
| `Ctrl+E` | Apre l'editor audio |
| `Shift+E` | Apre l'editor audio e registra |
| `Ctrl+Shift+S` | Salva lo stato dell'insert selezionato come... (uno stato di traccia del Mixer; fuori dal Mixer è Salva come) |
| `Alt+R` | Renderizza gli insert armati in file wave |
| `Shift+Alt+R` | Renderizza gli insert selezionati in file wave |

## Browser

| Tasto | Cosa fa |
|---|---|
| `Up` / `Down` | File precedente, successivo (con anteprima) |
| `Shift+Up` / `Shift+Down` | File precedente, successivo nel canale selezionato |
| `Enter` | Carica il file nel canale selezionato |
| `Left` | Chiude la cartella, o va alla cartella superiore |
| `Right` | Apre la cartella |
| `F2` / `Shift+F3` | Risultato di ricerca precedente |
| `F3` | Risultato di ricerca successivo |
| `Ctrl+Up` | Chiude tutte le cartelle |

## Da sapere

- Mentre il pianoforte sulla tastiera del PC è attivo, i suoi tasti suonano note e la maggior parte delle scorciatoie a lettera singola è in pausa (`L` funziona ancora). Disattivalo con `Ctrl+T`.
- Una scorciatoia vale ovunque oppure in una sola finestra. Quella che appartiene a una finestra prevale sugli stessi tasti validi ovunque, finché quella finestra ha il focus.
- Alcune azioni non hanno un tasto predefinito, per esempio la palette di aggiunta rapida. Assegnagliene uno nell'editor.
- Nella Playlist, i tasti che spostano le clip spostano tutte le clip quando nessuna è selezionata. Il passo fine di `Alt+Left` e `Alt+Right` è un pixel allo zoom corrente.
- Le scorciatoie di LYNX SHARE funzionano anche mentre una finestra di plugin ha il focus, per esempio `Space`. Lettere e cifre semplici vanno prima al plugin, e `Esc` chiude la sua finestra.

## Correlati

- [Un giro della finestra](/wiki/tour/)
- [Impostazioni](/wiki/settings/)
- [Controller MIDI](/wiki/midi-controllers/)
- [Se vieni da FL Studio](/wiki/coming-from-fl-studio/)
