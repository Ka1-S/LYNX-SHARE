---
source: 9984128a33
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Ogni canale del [Channel Rack](/wiki/channel-rack/) ha una finestra di impostazioni. Una barra in alto contiene i controlli del canale. Le schede a sinistra della barra scelgono una pagina: quella dello strumento, `Impostazioni inviluppo / strumento` per il Sampler e il sintetizzatore, e `Funzioni varie`, la pagina con la chiave inglese. Ogni canale ha una sola finestra. Il suo titolo è il nome del canale con il suo insert del Mixer tra parentesi.

## Aprirla

- Fai clic sul pulsante con il nome del canale nel Channel Rack. Fai di nuovo clic per chiudere la finestra.
- Fai clic con il tasto destro sul nome del canale. Un canale Sampler ha `Impostazioni del sampler (intonazione, inviluppo, reverse)...`, il sintetizzatore ha `Impostazioni del synth (oscillatori, inviluppo, filtro)...` e gli altri canali con una finestra hanno `Impostazioni del canale...`.
- `Funzioni varie (polifonia, gruppi di taglio, arpeggiatore)...` nello stesso menu apre la finestra sulla pagina `Funzioni varie`. Funziona per ogni canale.
- Trascina un sample sul rack: si apre la finestra del nuovo canale. Tieni premuto `Alt` mentre lo rilasci per lasciarla chiusa.

Un canale con un plugin ospitato apre invece la finestra del plugin. Per un canale così, `Funzioni varie...` apre una finestra con la sola pagina `Funzioni varie`.

`Vista › Allinea tutti gli editor dei canali` (`Shift+F12`) sposta ogni finestra di canale aperta nella posizione di quella attiva. Nei layout a lancio di clip e Semplice la voce si trova in `Vista › Finestre e strumenti`.

## La barra d'intestazione

| Parte | Cosa fa |
|---|---|
| `ON` | Canale attivo o disattivo (mute) |
| `PAN` | Il panning del canale |
| `VOL` | Il volume del canale |
| `PITCH` | Intona il canale entro l'intervallo impostato da RANGE. Il valore è mostrato in cent |
| `ESTENSIONE` | Di quanti semitoni la manopola PITCH arriva in ciascuna direzione, da 0 a 48. Il valore predefinito è 2 |
| `TRACK` | L'insert del Mixer attraverso cui suona il canale. Trascinalo o usa la rotella per sceglierne un altro. Un doppio clic mostra quell'insert nel [Mixer](/wiki/mixer/). Il suo menu del tasto destro ha `Assegna a una traccia del Mixer libera` |

Fai clic con il tasto destro su una manopola per il menu del suo valore. PAN, VOL e PITCH possono essere automatizzati. Tieni il mouse su una scheda per vederne il nome.

## La barra del titolo della finestra

Quando la finestra è agganciata alla finestra principale, la sua barra del titolo ha altri pulsanti:

| Parte | Cosa fa |
|---|---|
| ▸ (`Menu del plugin`) | Il menu del canale: `Piano Roll`, `Sostituisci`, `Elimina...`, i preset, `Rinomina, colore e icona...`, `Cambia colore...`, `Colore casuale`, `Scala` e `Separato`. Le voci che la finestra non può eseguire sono in grigio. La sua colonna `Canale` ha `Salva lo stato del canale come...`, `Sfoglia gli stati del canale` e `Instrada a una traccia del Mixer libera` (`Ctrl+L`) |
| Ingranaggio (`Mostra / nascondi l'intestazione`) | Nasconde o mostra la barra d'intestazione. La finestra di ogni canale ricorda la scelta |
| `-` (`Riduci alla barra del titolo`) | Riduce la finestra alla sua barra del titolo. Fai di nuovo clic per la finestra intera. La volta successiva la finestra si apre allo stesso modo |
| Nome del preset e frecce | Mostrati per gli strumenti con preset. Fai clic sul nome per l'elenco, oppure scorri con le frecce |

Fai clic con il tasto destro sulla barra del titolo per rinominare il canale. `Scala` imposta la dimensione della finestra: `Host` o una percentuale. La dimensione viene salvata con il progetto.

`Separato` indica se la finestra fluttua per conto suo invece di essere agganciata. Si imposta con `Separa tutti i nuovi plugin` nelle [Impostazioni](/wiki/settings/).

## Le pagine

| Scheda | Mostrata per | Cosa contiene |
|---|---|---|
| `Impostazioni del sample` | Canali Sampler e canali di clip audio | Il sample e come viene riprodotto (vedi sotto) |
| `Editor del plugin` | Altri strumenti integrati | Le impostazioni dello strumento |
| `Impostazioni inviluppo / strumento` | Il Sampler e il sintetizzatore | Gli inviluppi di filtro e di intonazione e gli LFO |
| `Opzioni del plugin` | Fruity Slicer e alcuni altri motori FL, al posto di `Impostazioni inviluppo / strumento` | Gli inviluppi e gli LFO della voce (Panning, Volume, Mod X, Mod Y, Pitch) e il suo filtro |
| `Matrice di modulazione` | Braid | Quale inviluppo, LFO o sorgente MIDI muove quale manopola di Braid, e di quanto |
| `Funzioni varie` | Ogni canale | Livelli, polifonia, tempo, tracking, gruppi di taglio, arpeggiatore, echo delay |

La finestra del Sampler mantiene una sola dimensione su tutte le sue schede. Le altre finestre assumono la dimensione della scheda che mostrano.

## La pagina Sample

| Parte | Cosa fa |
|---|---|
| Riga `File` | Il pulsante di caricamento (`Carica file sample... / Cronologia sample`), `Individua il sample nel browser` e `Rimuovi il sample` |
| `Contenuto` | Le opzioni di caricamento di FL, conservate per i progetti FL, e il `Modalità declick` |
| `Riproduzione` | `Offset di inizio`, il loop `Inizio` ed `End`, `Usa i punti di loop` e `Loop ping-pong` |
| `Time stretching` | `Pitch`, `Mult`, `Tempo` e il riquadro `Modalità`. Vedi [Modalità di stretch e warp](/wiki/stretch-and-warp-modes/) |
| `Effetti precalcolati` | `Rimuovi offset DC`, `Normalizza`, `Reverse`, `Inverti polarità`, `Dissolvenza stereo`, `Scambia stereo` e le manopole `Inizio smp`, `Durata`, `In`, `Out`, `Crossfade` e `Rifila` |
| Forma d'onda | Fai clic per ascoltare il sample in anteprima. La rotella ingrandisce. Trascina il marker di inizio e le linee del loop. Clic con il tasto destro per il suo menu, con `Ricarica`, `Salva con nome...`, `Individua il file` e `Modifica nell'editor audio` |

Trascinare un sample dal [Browser](/wiki/browser/) sulla forma d'onda sostituisce il sample del canale.

### Extra di LYNX

Sotto la forma d'onda, il gruppo `Extra di LYNX` contiene i controlli del Sampler per cui la pagina di FL Studio non ha spazio: `Gain`, `Attack`, `Decay`, `Sustain`, `Release`, `Cutoff`, `Risonanza`, il tipo di filtro (`Passa-basso`, `Passa-banda`, `Passa-alto`, `Notch`), `Taglia se stesso` (una nuova nota interrompe la precedente, ideale per hi-hat e 808), `Porta` e `Modulazione (inviluppi e LFO)...`.

Il canale di una clip audio non ha il gruppo `Riproduzione` né gli extra di LYNX, perché una clip della Playlist riproduce il suo sample per intero.

## La pagina Misc

| Sezione | Cosa contiene |
|---|---|
| `Regolazione dei livelli` | Scostamenti che si sommano ai valori della barra d'intestazione: `Pan`, `Vol`, `Mod X`, `Mod Y` |
| `Polifonia` | `Max` (il massimo di note contemporanee), `Slide` (il tempo di glide), `Porta` e `Mono` |
| `Tempo` | `Gate` (le note lunghe vengono tagliate a questa lunghezza), `Shift` (ritarda le note, fino a uno step), `Swing` e `Full porta` |
| `Tracking` | `Vol` o `Tonalità`, poi `Pan`, `Mod X`, `Mod Y` e `Medi`: come la velocity o la tonalità della nota muovono questi valori |
| `Gruppo` | Due caselle numeriche, `Taglia` (il gruppo che questo canale taglia) e `Da` (il gruppo che taglia questo canale), e `Taglia se stesso`. Una nota di questo canale ferma i canali la cui casella `Da` contiene il gruppo della sua casella `Taglia`. `Taglia se stesso` è lo stesso interruttore di `Taglia se stesso` nella pagina Sample |
| `Arpeggiatore` | Sei pulsanti di direzione nel titolo della sezione (`Off`, `Up`, `Down`, `Su e giù`, `Su e giù (ripete gli estremi)`, `Casuale`), le manopole `Tempo` (tempo dello step) e `Gate`, le caselle numeriche `Estensione` e `Ripetizioni`, `Slide` e l'elenco `Accordo` |
| `Echo delay / fat mode` | `Feed`, `Pan`, `Mod X`, `Mod Y`, `Pitch`, `Tempo`, `Echi`, `Ping pong` e `Fat mode` |
| `Nota fondamentale` | `Ripristina` (a C5), `Attiva il pitch principale`, `Aggiungi al tasto`, il cursore `Intonaz. fine` (dal centro) e una tastiera per scegliere la nota fondamentale |

## Vedi anche

- [Channel Rack](/wiki/channel-rack/)
- [Modalità di stretch e warp](/wiki/stretch-and-warp-modes/)
- [Editor audio](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
