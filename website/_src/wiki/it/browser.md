---
source: 39fa82e8c1
---
![Il Browser a sinistra con le sue tre schede, la casella di ricerca, l'albero delle cartelle e la barra di anteprima](/assets/img/wiki/browser-tree.webp)

Il Browser elenca le tue cartelle di sample, il contenuto del progetto corrente e i plugin che LYNX SHARE conosce. Premi `Alt+F8` per mostrarlo o nasconderlo. `F8` da solo apre il selettore plugin, una vista separata a schermo intero con ogni strumento ed effetto.

## Caricare un sample nel progetto

1. Premi `Alt+F8` per mostrare il Browser.
2. Nella scheda `TUTTO`, fai clic su una cartella per aprirla.
3. Fai clic su un file audio per ascoltarlo. `Up` e `Down` scorrono i file e ne fanno sentire l'anteprima.
4. Trascina il file nel [Channel Rack](/wiki/channel-rack/) per ottenere un nuovo canale con il sample, oppure fai clic destro sul file e scegli `Apri in un nuovo canale`.
5. Oppure trascina il file nella [Playlist](/wiki/playlist/) per ottenere una clip audio.

## Schede

| Scheda | Cosa mostra |
|---|---|
| TUTTO | Il progetto corrente, il database dei plugin e ogni cartella di sample |
| PROGETTO | Solo ciò che usa il progetto corrente: pattern, effetti, generatori, automazione, file audio |
| PREFERITI | I file e le cartelle che hai contrassegnato (clic destro, poi `Preferiti`) |

## Sfogliare e ascoltare l'anteprima

- Fai clic su una cartella per aprirla o chiuderla. Clic destro per un menu (comprimi tutto, mostra nel file manager).
- Fai clic su un file audio per ascoltarlo. La barra di anteprima sotto l'elenco ne mostra la forma d'onda. Fai clic sulla barra per riascoltare il file, oppure trascina da lì come se fosse il file.
- Il pannello sopra la barra di anteprima mostra data, dimensione e percorso del file selezionato.
- Viene elencato ogni file audio che LYNX SHARE può caricare: WAV, AIFF, FLAC, OGG, Opus, audio WebM / Matroska, MP3, WavPack, M4A e AAC. Il filtro `Audio` e il menu Tipi di file usano lo stesso elenco.

## Usare un sample

| Azione | Cosa fa |
|---|---|
| Doppio clic | Riascolta il file, come in FL Studio. Con l'extra di LYNX `Doppio clic su un sample nel Browser per aggiungerlo a un nuovo canale (LYNX)` aggiunge un nuovo canale con il sample, e sempre nel layout Clip-launch |
| Clic destro › `Apri in un nuovo canale` | Nuovo canale con il sample |
| Trascina nel Channel Rack | Nuovo canale, oppure rilascia su una riga per caricarlo lì |
| Trascina nella Playlist | Clip audio |
| `Enter` | Carica il file nel canale selezionato |
| `Shift+Up` / `Shift+Down` | Passa al file precedente o successivo e lo carica nel canale selezionato |

L'ultimo ti permette di provare sample diversi sul posto mentre il pattern suona.

Il menu del clic destro su un sample ha anche `Invia alla Playlist come clip audio`, `Apri in un nuovo canale Sampler`, `Apri in un nuovo canale Fruity Granulizer`, `Apri in un nuovo canale Fruity Slicer`, `Apri in un nuovo canale Slicex` e `Analizza sample...` (sotto).

## Altri tipi di file

- **Progetto**: il doppio clic lo apre.
- **File MIDI**: il doppio clic lo apre come progetto.
- **SoundFont o SFZ**: il clic ne fa sentire l'anteprima, il doppio clic crea un canale LYNX Soundfont (o lo carica in quello selezionato). Per un `.sf2` o un `.sf3`, clic destro › `Apri in DirectWave` apre il preset come nuovo canale DirectWave e `Invia al DirectWave selezionato` lo carica nel canale DirectWave selezionato.
- **Strumento DirectWave, GigaStudio o Kontakt** (`.dwp`, `.dwb`, `.gig`, `.nki` non protetto): il doppio clic, o clic destro › `Apri in un nuovo canale`, crea con esso un canale DirectWave, e `Invia al canale selezionato` lo carica nel canale DirectWave selezionato. Un `.gig` con più strumenti chiede quale aprire. Le librerie Kontakt protette vengono rifiutate.
- **Preset del Mixer**: il doppio clic lo carica negli insert del Mixer selezionati, oppure trascinalo su un insert.
- **Preset di effetto**: trascinalo su un insert del Mixer.

## Database dei plugin

La voce Database dei plugin elenca gli strumenti e gli effetti integrati di LYNX SHARE e i plugin installati. `Shift+F8` ci porta direttamente.

- Fai doppio clic su uno strumento per aggiungerlo come nuovo canale, oppure trascinalo nel Channel Rack.
- Fai doppio clic su un effetto per aggiungerlo all'insert del [Mixer](/wiki/mixer/) selezionato, oppure trascinalo su un insert o su uno slot di effetto.
- Fai clic destro su un plugin e scegli `Rinomina...` per rinominarlo. Non ha un tasto predefinito: `F2` è il tasto di FL Studio per il risultato di ricerca precedente.
- Fai clic destro su un plugin e scegli `Sposta nella cartella` per ordinare i plugin in cartelle. Il menu degli slot del Mixer e il menu di aggiunta del Channel Rack elencano poi ogni cartella di primo livello.
## Analizzare un sample

![Il pannello Analizza campione: tempo, tonalità, durata in battute e loudness di un loop, con i pulsanti per usarli nel progetto](/assets/img/wiki/analyse-sample.webp)

`Strumenti › Analizza sample...` apre un pannello che legge un file audio e ti dice come usarlo nel progetto. Si apre anche dal menu del clic destro di un sample nel Browser, dal menu di una clip audio nella Playlist, dal menu di un canale del Channel Rack e dal pulsante `Analizza` di un download recente. Rilascia un file o un link sul pannello, oppure fai clic su `Apri file...`.

| Riga | Cosa mostra |
|---|---|
| `Tempo` | Il tempo in BPM e quanto è sicura la lettura, ricavata dai dati di tempo del file, dal suo nome o dal suo audio. ÷2 e ×2 correggono una lettura a metà o a doppia velocità |
| `Tonalità` | La tonalità con il suo codice Camelot e la sua tonalità relativa, e la tonalità e la scala da impostare in NewTone o Auto-Tune |
| `Durata` | La durata in battute al tempo del progetto e al tempo proprio del file |
| `Loudness` | La loudness integrata (LUFS) e il true peak |

- `Usa nel progetto` imposta tempo e tonalità del progetto su quelli del sample (quelli spuntati; un passo di annullamento ciascuno).
- `Adatta al tempo del progetto` adatta la clip al tempo del progetto mantenendone l'intonazione (Auto-warp). Un file viene prima aggiunto alla Playlist.
- Trascina la forma d'onda nella Playlist o nel Channel Rack, oppure usa `Invia alla Playlist`, `Modifica nell'editor audio...`, `Appunti...` (Converti in MIDI) e, per una clip della Playlist, `Stem...`.

L'analisi gira in background e viene ricordata per ogni file, quindi riaprendolo i valori compaiono subito.

## Download recenti

La voce `Download recenti`, dopo il Database dei plugin, elenca i file audio arrivati nella tua cartella Download negli ultimi 30 giorni, i più recenti per primi, e i file salvati da `Scarica audio da un link...`. I download non terminati sono esclusi. Punta un file e fai clic su `Analizza` per aprirlo nel pannello di analisi.

La cartella viene tenuta d'occhio solo dopo che hai aperto la voce per la prima volta, con le notifiche di modifica del sistema. Quando arriva un nuovo file audio, un avviso propone di analizzarlo. Fai clic destro sulla voce per `Apri la cartella Download`, `Apri la cartella Downloaded di LYNX`, `Scarica audio da un link...` e `Hide Recent downloads (Settings › LYNX extras)`. L'interruttore è `Download recenti nel Browser (LYNX)` negli extra di LYNX, attivo per impostazione predefinita.

## Scaricare audio da un link

`Strumenti › Scarica audio da un link...`, il campo `Scarica da un link` del pannello di analisi o un link rilasciato sul pannello salvano un file dal web in `Documents/LYNX/Downloaded`, lo elencano tra i Download recenti e lo analizzano.

- Accetta link diretti a file audio (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` e gli altri tipi audio) e elementi di Internet Archive, dei quali prende il primo file audio originale.
- Tutto il resto viene rifiutato: scaricalo con il tuo browser e LYNX SHARE lo elenca tra i Download recenti.
- Un file che risulta non essere audio viene eliminato. In modalità offline non viene scaricato nulla, e nulla viene sovrascritto.

Scarica e usa solo audio di cui hai i diritti: ne sei responsabile, così come del rispetto dei termini del sito.


## La scheda PROGETTO

I pattern elencati qui si possono selezionare con un clic per renderli il pattern corrente, aprire con un doppio clic nel [Piano Roll](/wiki/piano-roll/) o trascinare nella Playlist. La sezione del progetto corrente elenca anche la cronologia degli annullamenti: fai clic su un passaggio per tornare a quel punto.

## Ricerca

Premi `Ctrl+F` per mettere il cursore nella casella di ricerca. Cerca nella cartella selezionata (o in tutte le cartelle) e in quelle sotto. Nella scheda PROGETTO cerca tra gli elementi del progetto.

Tutte le parole devono corrispondere. La casella accetta anche `OR`, un segno meno per escludere una parola e i caratteri jolly `*`:

```
kick -loop
snare OR clap
hat*.wav
```

Le cartelle vengono indicizzate in background. `Aggiorna l'indice di ricerca` nel menu del Browser ricostruisce l'indice.

## Le tue cartelle

Usa `Aggiungi cartella` nell'elenco delle cartelle del Browser per aggiungere una cartella di sample, progetti o SoundFont. `Opzioni › Impostazioni dei file (cartelle di ricerca)` contiene le cartelle di ricerca.

## Tasti

I tasti freccia, `Enter`, `F2` e `F3` richiedono che il Browser abbia il focus.

| Comando | Tasto | Cosa fa |
|---|---|---|
| Mostra il Browser | `Alt+F8` | Mostra o nasconde il Browser |
| Selettore plugin | `F8` | Apre il selettore plugin a schermo intero |
| Database dei plugin | `Shift+F8` | Salta alla voce Database dei plugin |
| Cerca | `Ctrl+F` | Mette il cursore nella casella di ricerca |
| Scorri e ascolta | `Up` / `Down` | Seleziona il file precedente o successivo e lo riproduce |
| Chiudi cartella | `Left` | Chiude una cartella o va alla cartella superiore |
| Apri cartella | `Right` | Apre una cartella |
| Carica | `Enter` | Carica il file nel canale selezionato |
| Scorri e carica | `Shift+Up` / `Shift+Down` | Passa al file precedente o successivo e lo carica nel canale selezionato |
| Risultato precedente | `F2` / `Shift+F3` | Seleziona l'elemento precedente che corrisponde alla ricerca |
| Risultato successivo | `F3` | Seleziona l'elemento successivo che corrisponde alla ricerca |
| Comprimi struttura | `Ctrl+Up` | Chiude tutte le cartelle |

## Da sapere

- Rimuovere una cartella dall'elenco non la elimina dal disco.
- `F8` e `Alt+F8` sono cose diverse. `F8` è il selettore plugin, `Alt+F8` è il Browser.
- I risultati della ricerca vengono da un indice costruito in background. `Aggiorna l'indice di ricerca` nel menu del Browser lo ricostruisce.
- `Enter` carica il file nel canale selezionato. Il doppio clic su un sample lo fa solo riascoltare, a meno che non sia attivo l'extra di LYNX `Doppio clic su un sample nel Browser per aggiungerlo a un nuovo canale (LYNX)` (il layout Clip-launch lo aggiunge sempre).

## Correlati

- [Channel Rack](/wiki/channel-rack/)
- [Plugin di terze parti](/wiki/plugins/)
- [Formati di file](/wiki/file-formats/)
- [Annulla e cronologia](/wiki/undo-history/)
- [Strumenti ed effetti](/instruments-and-effects/)
