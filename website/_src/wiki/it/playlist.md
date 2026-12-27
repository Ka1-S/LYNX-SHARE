---
source: a78af7eb3d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La Playlist con clip sulle tracce](/assets/img/playlist.webp)

La Playlist è dove i pattern diventano un brano. Contiene tre tipi di clip sulle sue tracce: clip di pattern, clip audio e clip di automazione. Premi `F5` per mostrarla o nasconderla, e `Enter` per ingrandirla o ripristinarla.

Il trasporto ha due modalità. La modalità Pattern riproduce il pattern corrente in loop. La modalità Song riproduce la Playlist. Premi `L` per passare dall'una all'altra.

## Piazzare un pattern nel brano

1. Premi `F5` per mostrare la Playlist.
2. Nel pannello Picker, fai clic su un pattern. Il Picker elenca i pattern, l'audio e l'automazione del progetto, e quello su cui fai clic diventa la sorgente delle clip.
3. Premi `P` per la Matita.
4. Fai clic su una traccia per piazzare la clip. Tieni premuto il pulsante e trascina per posizionarla.
5. Premi `B` per il Pennello e trascina lungo una traccia per dipingere clip una dopo l'altra.
6. Premi `L` per la modalità Song, poi `Space` per riprodurre.

I file audio si possono trascinare dal [Browser](/wiki/browser/) sulla Playlist. `Ctrl+V` incolla anche i file audio o MIDI copiati in Esplora file, nel Finder o in un file manager di Linux, alla posizione del cursore di riproduzione sulla traccia selezionata (`Ctrl+V pastes files copied in the file manager (LYNX)`, attivo per impostazione predefinita). Anche `File › Importa › File audio...` mette lì i file.

## Strumenti

![La barra degli strumenti della Playlist con la casella dell'arrangiamento, gli strumenti e la casella dello snap](/assets/img/wiki/playlist-tools.webp)

Le lettere funzionano mentre il pianoforte sulla tastiera del PC (`Ctrl+T`) è spento.

| Strumento | Tasto | Cosa fa |
|---|---|---|
| Matita | `P` | Il clic piazza la clip del Picker |
| Pennello | `B` | Trascinando dipinge clip una dopo l'altra |
| Gomma | `D` | Il clic o il trascinamento elimina |
| Mute | `T` | Il clic o il trascinamento silenzia o riattiva le clip |
| Taglierino | `C` | Trascina una linea per tagliare attraverso le clip, il clic taglia in quel punto |
| Lazo | `E` | Trascinando disegna un riquadro di selezione. `Shift` aggiunge, o toglie quando la prima clip che incontra è selezionata |
| Zoom | `Z` | Il clic ingrandisce, trascinare un intervallo ingrandisce su di esso, il clic destro riduce |
| Ascolta | `Y` | Il clic o il trascinamento riproduce da quel punto |
| Slip | `S` | Trascinando fa scorrere il contenuto della clip dentro la clip |

## Lavorare con le clip

- Trascina una clip per spostarla. `Shift`+trascina ne fa una copia.
- Trascina la fine di una clip per ridimensionarla. Trascinare l'inizio la rifila mentre il contenuto resta al suo posto.
- Il clic destro elimina una clip. `Ctrl`+trascina seleziona. Nel Pattern layout `Ctrl`+clic seleziona una clip da sola e `Ctrl+Shift`+clic la aggiunge alla selezione o la toglie, come in FL Studio 2026. Il Clip-launch layout e il Simple layout mantengono `Ctrl`+clic per questo.
- Fai doppio clic su una clip per aprirla.
- Il pulsante in alto a sinistra di una clip apre il menu della clip (rendi unica, rinomina e colora, spezza e, per l'audio: pitch, adatta al tempo, reverse).
- Il menu di una clip audio segue il layout di FL Studio su due colonne. La colonna sinistra ha la sezione `Clip audio` (`Anteprima`, `Silenziato`, `Rinomina e colora...`, `Cambia colore...`, `Colore casuale`, `Cambia icona...`, `Seleziona canale di origine`, `Impostazioni del canale`, `Rendi unico`, `Seleziona tutte le clip simili`, `Delete`, `Proprietà...`) e la sezione `Regione` (`Seleziona regione`, `Spezza`). La colonna destra ha `Sample` (`Rendi unico come campione`, `Modifica campione`, `Estrai stem dal sample`, `Rileva il tempo`, `Adatta al tempo`), `Automazione` (`Automatizza › Panning` o `Volume`, `Dissolvenza incrociata con`) e `Dissolvenze` (`Reimposta dissolvenze`). Le voci proprie di LYNX SHARE, come `Dividi qui`, `Reverse`, `Normalizza` e `Converti in MIDI`, vengono per ultime, sotto una linea.
- `Automatizza › Panning` o `Volume` crea una clip di automazione lunga quanto la clip audio, sulla sua traccia, per il pan o il volume della regolazione Levels del canale.
- Tieni premuto `Alt` mentre trascini per ignorare lo snap.
- Le clip audio hanno maniglie di fade e un gain della clip che trascini su o giù. Clicca con il tasto destro su una maniglia di fade per il suo menu, con `Crea dissolvenza incrociata`. Clicca con il tasto destro sulla maniglia del gain per `Azzera gain` e `Normalizza`.
- `Shift+M` attiva Stretch: ridimensionare una clip audio allora allunga l'audio invece di tagliarlo.
- Per tenere fermo un punto dell'audio mentre allunghi, fai clic destro sul pulsante STRETCH e attiva `Stretch dalla posizione nel brano (LYNX)`. Metti la posizione nel brano dentro la clip: uno spillo la mostra sulla striscia sotto il titolo della clip. Trascina un battito di quella striscia fino alla linea della griglia che vuoi, da un lato o dall'altro dello spillo, oppure gira la rotellina sopra di essa.
- Quando lo zoom mostra i campioni di una clip audio, la linea al suo centro si attenua, così l'onda si legge da sola. `Playlist › Vista › Linea centrale sulle clip audio` offre anche la linea di FL Studio e nessuna linea.
- `Shift+Left` e `Shift+Right` spostano le clip selezionate di uno step di snap, `Shift+Up` e `Shift+Down` di una traccia. `Alt+Left` e `Alt+Right` le spostano di un pixel dello schermo allo zoom corrente, senza snap. Se nessuna clip è selezionata, si spostano tutte le clip.
- `Rendi unico come campione` nel menu di una clip audio dà alla clip un nuovo file che contiene ciò che ha suonato, con intonazione, stretch e reverse già nell'audio.
- Una clip audio con warp marker li mostra come piccole bandiere sul bordo superiore. Trascina una bandiera di lato per spostare il marker.

### Quando Auto-warp sbaglia il tempo

Auto-warp legge il tempo prima dal nome del file (`loop_140bpm.wav`), altrimenti dall'audio. Dal solo audio può finire su un tempo imparentato invece di quello giusto: la metà o il doppio (70 invece di 140 BPM), oppure due terzi o tre mezzi (uno shuffle letto come dritto). La clip allora suona due volte più veloce, a metà velocità o fuori tempo. Per correggerlo, apri la clip nell'editor audio (`Modifica campione` nel menu della clip), attiva `Marker di warp › Mostra i marker di warp` nel suo menu e fai clic destro sulla corsia di warp sopra la forma d'onda, sul primo battere. Gli stessi comandi sono in `Marker di warp`:

- `Warp from here (start at … BPM)` rifà il warp partendo dal tempo del progetto. Imposta prima il tempo del progetto sul tempo reale del loop, se lo conosci.
- `Warp … BPM from here` mette i marker direttamente al tempo del progetto, senza analisi. Usalo per un loop suonato con il click.
- `Warp as …-bar loop` adatta l'intero file a quel numero di battute. Usalo per un loop lungo esattamente 1, 2, 4 o 8 battute.
- `Imposta 1.1.1 qui` sposta l'inizio della battuta sul marker quando il tempo è giusto ma la clip parte mezzo beat fuori.

`Rimuovi tutti i marker di warp` e `Ctrl+Z` riportano la clip com'era.

## Menu Edit e Select

Il menu della Playlist ha un sottomenu `Modifica` e uno `Seleziona`. `Modifica` contiene i comandi sulle clip: taglia, copia e incolla, `Sposta a sinistra`, `Sposta a destra`, `Sposta su`, `Sposta giù`, `Rendi unico`, `Rendi unico come campione`, `Inserisci spazio`, `Elimina spazio`, i comandi di unione e le opzioni di fade. `Seleziona` ha `Seleziona per sorgente selezionata` (`Shift+C`), `Inverti selezione` (`Shift+I`), `Deseleziona` (`Ctrl+D`), le clip mute e quelle sovrapposte, e `Lazo magico`. Con `Lazo magico` attivo, muovi il mouse in un giro intorno alle clip, senza premere un pulsante, per selezionarle.

## Tracce

Nell'intestazione di una traccia, il clic seleziona, `Ctrl`+clic aggiunge o toglie, `Shift`+clic seleziona un intervallo e il clic destro apre il menu della traccia. `Shift`+rotella sposta la traccia su o giù. La spia della traccia la silenzia (clic) o la mette in solo (`Ctrl`+clic o clic destro). Trascina il divisore tra due tracce per ridimensionarne una, oppure `Shift`+trascina per ridimensionarle tutte.

Un semplice trascinamento sull'intestazione di una traccia sposta la traccia su o giù, con il suo gruppo; trascinata a destra o a sinistra entra in un gruppo o ne esce. È `Trascinare l'intestazione di una traccia la sposta (LYNX)` in Settings › LYNX extras, attivo per impostazione predefinita. FL Studio non fa nulla con quel trascinamento, e con l'extra disattivato solo `Alt`+trascina sposta una traccia. `Alt+Up` e `Alt+Down` spostano le tracce selezionate.

Con `Collega le tracce della Playlist alle tracce del mixer` attivo, il mute di una traccia e l'interruttore della sua traccia del mixer vanno insieme: silenziare l'uno silenzia l'altro, così entrambi mostrano sempre lo stesso stato.

`Vista` nel menu della Playlist sceglie cosa mostrano le intestazioni delle tracce: `Mostra i controlli sulle tracce audio`, `Mostra i livelli sulle tracce audio` e `Mostra i livelli sulle tracce strumento`.

`Modalità traccia` nel menu della traccia rende una traccia `Non assegnata`, una `Traccia audio` o una `Traccia strumento`, come in FL Studio. `Traccia audio` elenca prima `Nuova/e traccia/e del mixer` e poi ogni insert del Mixer per numero e nome. La scelta vale per tutte le tracce selezionate. `Traccia strumento` ha `Usa un canale esistente`, `Altri plugin...` e l'elenco degli strumenti del Channel rack.

Il `+` in alto a sinistra nelle intestazioni delle tracce apre le stesse scelte per una nuova traccia: `Aggiungi traccia audio`, `Altri plugin...` e gli strumenti. Un clic destro su `+` aggiunge subito una traccia audio.

## Pattern Blocks

Con `Blocchi di pattern (progetto attuale)` attivo nel menu della Playlist, una sezione sotto le tracce ha una riga per pattern. Lì la Matita mette un blocco e lo trascina lungo la sua riga, il Pennello dipinge blocchi e la Gomma li elimina. Il clic destro cancella con qualsiasi strumento.

## Righello, loop e marker

- Fai clic sul righello per impostare la posizione del brano.
- Il trascinamento con il tasto destro, `Ctrl`+trascina o doppio clic e trascina sul righello crea una selezione temporale, che è anche il loop. `Shift`+trascina la sposta.
- `Ctrl+Ins` inserisce la durata della selezione temporale su tutte le tracce, `Ctrl+Del` la rimuove.
- `Alt+T` aggiunge un marker. Fai clic su un marker per saltarci.
- `Ctrl`+rotella ingrandisce, `Alt`+rotella cambia l'altezza delle tracce.
- La striscia sopra il righello mostra l'intero brano. Trascinala per scorrere, o trascina i bordi della sua finestra per fare zoom. Un semplice clic lì non fa nulla, così un clic pensato per il righello non può spostare la vista.

### Marker del file nelle clip audio

Un file WAV può contenere marker inseriti da un altro programma, come punti cue, regioni con nome, un loop e informazioni sul tempo. LYNX SHARE li legge quando il file è un `.wav`:

- **I punti cue** appaiono come piccole bandiere sul bordo superiore della clip audio con una linea sottile lungo la clip: arancione per un marker, blu per l'inizio di una regione e un blu più scuro per la sua fine. I loro nomi vengono dal file. Punta una bandiera e la barra dei suggerimenti ne mostra il nome.
- **Le regioni** sono punti cue con una durata. Clic destro sulla clip e apri `Regione › Seleziona regione`: la lista ha `Intera` e ogni punto cue con il suo nome, e sceglierne uno seleziona quella parte della clip.
- `Copia i marker del file nella Playlist` nel menu della clip aggiunge i marker del file ai marker propri della Playlist (`Alt+T` ne aggiunge uno a mano).
- Il **loop** del file (il primo nel suo chunk `smpl`) diventa il loop del sample. Vengono letti anche le sue informazioni sul **tempo** (i beat `acid`) e il numero di slice di FL.

Quando esporti un WAV, le caselle `Informazioni di tempo`, `Marker di loop` e `Marker della playlist` della finestra di esportazione li riscrivono nel file: i marker della Playlist come punti cue con i loro nomi, il loop e il tempo. Vedi [Esportazione](/wiki/exporting/).

Cosa non viene letto: i marker in altri tipi di file (AIFF, FLAC, MP3 e così via), nei file WAV il cui nome non finisce in `.wav`, o nei file WAV a 64 bit (RF64); e il riferimento orario broadcast e i dati `iXML`. Questi file suonano, ma senza i loro marker.

## Automazione

Fai clic destro su una manopola o un fader e scegli `Crea clip di automazione`. La clip appare sulla Playlist. Con la Matita, trascina i suoi punti e fai clic sulla curva per aggiungerne uno. Le corsie di automazione sotto le tracce sono facoltative e spente di default. Vedi [Automazione](/wiki/automation/).

Clic destro su un punto per il suo menu. La sua lista `Modalità` ha i 13 modi di curva di FL Studio per il segmento che finisce in quel punto: `Smussa`, `Hold`, tre curve singole, tre curve doppie, `Mezza sinusoide`, `Scalini`, `Scalini morbidi`, `Impulso` e `Onda`. Un nuovo punto prende il modo usato per ultimo. I modi vengono letti e scritti nei file .flp.

## Arrangiamenti

La casella dell'arrangiamento nella barra degli strumenti passa da un arrangiamento all'altro. Un progetto può averne diversi.

## Tasti

| Comando | Tasto | Cosa fa |
|---|---|---|
| Seleziona tutto | `Ctrl+A` | Seleziona ogni clip |
| Copia, taglia, incolla | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copia, taglia o incolla clip |
| Duplica | `Ctrl+B` | Duplica la selezione |
| Elimina | `Del` | Elimina le clip selezionate |
| Elimina con ripple | `Shift+Del` | Elimina le clip selezionate e chiude gli spazi |
| Modifica ripple | `Shift+S` | Attiva o disattiva la modifica ripple |
| Mute, riattiva | `Alt+M` / `Shift+Alt+M` | Silenzia o riattiva le clip selezionate |
| Spostare le clip | `Shift+Left` / `Shift+Right` | Sposta le clip selezionate di uno step di snap |
| Spostare su un'altra traccia | `Shift+Up` / `Shift+Down` | Sposta le clip selezionate di una traccia |
| Spostamento fine delle clip | `Alt+Left` / `Alt+Right` | Sposta le clip selezionate di un pixel dello schermo, senza snap |
| Sposta tracce | `Alt+Up` / `Alt+Down` | Sposta le tracce selezionate su o giù |
| Affetta | `Ins` | Affetta la clip sotto il mouse alla linea della griglia più vicina |
| Rendi unico | `Ctrl+Shift+V` | Rende uniche le clip selezionate |
| Unisci | `Ctrl+G` | Unisce le clip di pattern |
| Stretch | `Shift+M` | Attiva Stretch per ridimensionare le clip audio |
| Inserisci tempo | `Ctrl+Ins` | Inserisce la durata della selezione temporale su tutte le tracce |
| Elimina tempo | `Ctrl+Del` | Rimuove la selezione temporale su tutte le tracce |
| Aggiungi marker | `Alt+T` | Aggiunge un marker |
| Zoom | `PageUp` / `PageDown` | Ingrandisce o riduce |
| Adatta con lo zoom | `Shift+4` | Zooma per mostrare tutto |
| Ingrandisci | `Enter` | Ingrandisce o ripristina la Playlist |

## Da sapere

- La Playlist si sente solo in modalità Song. In modalità Pattern, `Space` riproduce il pattern corrente, qualunque cosa ci sia sulle tracce.
- `Vista › Layout › Clip-launch (Ableton Live)` aggiunge una griglia di clip e scene accanto alla Playlist. È facoltativo. Vedi [Layout](/wiki/layouts/).
- Con più clip di automazione sovrapposte su un solo controllo, la scelta di quale suoni può differire da quella di FL Studio (note di rilascio 0.1.25).
- Come in FL Studio, un pattern suona da una sola clip alla volta. Quando parte una clip successiva dello stesso pattern, su qualsiasi traccia, la clip precedente non avvia più note da lì in poi. Le clip di pattern diversi suonano insieme. Questo vale nei nuovi progetti e nei progetti di FL Studio. Un progetto .lynx salvato prima della 0.1.27 continua a suonare ogni clip per intero.
- Un tempo spostato da un controller MIDI collegato non ridimensiona le clip audio.
- Su Linux, il video richiede FFmpeg.

## Correlati

- [Channel Rack](/wiki/channel-rack/)
- [Automazione](/wiki/automation/)
- [Registrazione](/wiki/recording/)
- [Esportazione](/wiki/exporting/)
- [Layout](/wiki/layouts/)
- [Modalità stretch e warp](/wiki/stretch-and-warp-modes/)
