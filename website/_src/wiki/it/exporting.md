---
source: d6e920a0fe
review: export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
![La finestra di esportazione con WAV selezionato: intervallo, coda e file a sinistra, formato a destra, opzioni del mix sotto](/assets/img/wiki/export.webp)

Tutto ciò che esce da LYNX SHARE passa da `File › Esporta`. I formati audio (WAV, MP3, OGG, FLAC, AIFF e M4A) condividono un'unica finestra di esportazione. MIDI, progetti FL Studio, set di Ableton Live, file DAWproject e progetti zippati hanno voci proprie nello stesso menu. Il formato `MID` della finestra di esportazione scrive le note in un file MIDI, da solo o accanto all'audio (`Salva anche`), e `File › Esporta › File MIDI...` apre la finestra con `MID` scelto.

## Esportare il brano come WAV

1. Scegli `File › Esporta › File Wave...`.
2. Lascia `Estensione` su `Brano (Playlist)` e `File` su `Un file (il mix)`.
3. Scegli un `Profondità di bit`: 16 bit, 24 bit o 32 bit (float).
4. Imposta `Coda` su `Lascia il resto`, così riverberi e release si spengono dopo l'ultima battuta.
5. Clicca `Esporta...`, scegli un nome e una cartella e aspetta il render.
6. Alla fine LYNX SHARE ti dice dove è finito il file e il suo livello di picco.

`Ctrl+R` apre la finestra con il formato che hai esportato per ultimo. `Ctrl+Shift+R` la apre su MP3.

## Cosa renderizzare

| Impostazione | Cosa fa |
|---|---|
| `Estensione` | `Brano (Playlist)`, `Pattern corrente` o `Selezione della Playlist` |
| `Riproduci` | Quante volte l'intervallo suona nel file, da `Una volta` a 16 volte |
| `Coda` | `Taglia il resto` si ferma esattamente alla fine. `Lascia il resto` lascia spegnere il suono. `Riavvolgi il resto` mixa la coda all'inizio, per i loop |
| `Coda massima` | 3, 6, 12 o 30 secondi. La coda si ferma prima se il suono si è già spento |
| `File` | Un file, oppure gli stem (vedi sotto) |

## Formato di uscita

I pulsanti scelgono il formato. M4A viene offerto solo dove il sistema ha un encoder AAC: su Windows e macOS, non su Linux. `Salva anche` scrive altri formati dallo stesso render, con lo stesso nome.

| Formato | Opzioni |
|---|---|
| WAV | `Profondità di bit`: 16 bit, 24 bit o 32 bit (float). `Dither`: `Off`, `TPDF` o `TPDF + noise shaping` |
| MP3 | `Bitrate`, costante |
| OGG | Bitrate |
| FLAC | `Profondità di bit`, `Compressione` da `0 (più veloce)` a `8 (più piccolo)`, `Dither`. Senza perdita a ogni livello |
| AIFF | `Profondità di bit`: 16 bit o 24 bit. `Dither` |
| M4A | `Bitrate`: 96, 128, 160 o 192 kbps. AAC, scritto dall'encoder del sistema |

`Frequenza` e `Canali` valgono per ogni formato. `Canali` è `Stereo`, `Mono (entrambi i lati miscelati)`, `Mono (solo sinistro)` o `Mono (solo destro)`.

## Opzioni del mix

| Impostazione | Cosa fa |
|---|---|
| `Normalizza (picco a 0 dB)` | Alza o abbassa tutto il file in modo che il picco più forte raggiunga il fondo scala |
| `Effetti del Master` | Disattivo: gli effetti dell'insert Master sono in bypass |
| `Effetti degli insert` | Disattivo: gli effetti degli altri insert sono in bypass |
| `HQ per tutti i plugin` | I plugin usano la loro qualità di render. Disattivo: l'esportazione usa la qualità di riproduzione |
| `Riscaldamento dei plugin` | I plugin di terze parti elaborano un attimo di silenzio prima che l'esportazione inizi |
| `Disattiva la polifonia massima` | Toglie il limite di voci dei canali, così nessuna nota viene tagliata |
| `Rifila il silenzio della compensazione del ritardo` | Rimuove il silenzio che la compensazione della latenza dei plugin aggiunge all'inizio |
| `Informazioni di tempo`, `Marker di loop`, `Marker della playlist` | Solo WAV: salvano nel file il tempo, il loop e i marker della Playlist |
| `Mostra i file al termine` | Apre il file manager sul risultato |

## Qualità dell'esportazione: cosa può suonare diverso dalla riproduzione

Un'esportazione renderizza più veloce del tempo reale e, con `HQ per tutti i plugin` attivo (l'impostazione predefinita), alcuni plugin integrati passano a una modalità di rendering più fine, come fanno in FL Studio. Il file può quindi differire un po' da quello che hai sentito in riproduzione. Questi sono quelli che cambiano:

| Plugin | Nell'esportazione |
|---|---|
| Sampler, clip audio, Slicex | Interpolazione sinc a 32 punti invece dell'impostazione `Qualità di ricampionamento` (24 punti di default) |
| Sytrus (anche dentro Vocodex) | Il sovracampionamento di rendering della patch e tabelle più fini: la maggior parte delle patch gira sovracampionata 8 volte |
| 3x Osc | Il rendering HQ di FL Studio: gli oscillatori anti-aliasing renderizzano diverse copie sfasate |
| Fruity Granulizer | Sinc a 32 punti invece che a 24 |
| Wave Traveller | Un sinc a 256 tap invece di una curva a 6 punti |
| Ogun | Qualità 4, qualunque sia quella della patch |
| Love Philter | Sovracampionato due volte, con passi più fini |
| Fast Dist, la distorsione di Fruit Kick, Fruity WaveShaper | La curva dello shaper con interpolazione; l'interruttore HQ di WaveShaper viene forzato su attivo |

Con `HQ per tutti i plugin` disattivato, l'esportazione usa la qualità di riproduzione di tutti questi, quindi il file corrisponde a ciò che hai sentito. Un'esportazione in tempo reale (attraverso l'hardware) suona sempre con la qualità della riproduzione.

Alcune cose cambiano in ogni esportazione, qualunque cosa dica `HQ per tutti i plugin`:

- Sawer, SimSynth, Drumaxx e PoiZone renderizzano a passi propri di FL Studio, di un tick del PPQ del progetto, come fa il rendering di FL Studio. Mentre suoni, seguono il buffer audio.
- LYNX SoundFont e l'audio del video aspettano che i loro file finiscano di caricarsi, così all'inizio non manca nulla.
- I sampler che mantengono l'intonazione quando vengono allungati ricevono un pitch shifter per tutte le voci insieme, così nessuna nota parte in ritardo.

## Dither

`Dither` aggiunge un rumore minimo prima che i campioni vengano arrotondati a 16 o 24 bit. Trasforma l'errore di arrotondamento, che seguirebbe la musica e nelle dissolvenze piano può suonare come un ronzio granuloso, in un fruscio costante molto al di sotto della musica.

| Scelta | Cosa fa |
|---|---|
| `Off` | I campioni vengono solo arrotondati. Sceglila quando il file passa a un altro programma che lavora a una profondità maggiore |
| `TPDF` | Rumore triangolare di ±1 passo dell'ultimo bit, il dither standard. Il fruscio è piatto su tutto lo spettro |
| `TPDF + noise shaping` | Lo stesso rumore, con l'errore di arrotondamento spinto verso le frequenze più alte, dove l'orecchio è meno sensibile. È l'impostazione predefinita |

Il dither si applica solo a WAV, FLAC e AIFF a 16 e 24 bit. I file a 32 bit float conservano ogni valore esattamente, e gli encoder MP3, OGG e M4A fanno il proprio arrotondamento. Il rumore del dither parte sempre allo stesso modo, quindi due esportazioni dello stesso brano sono identiche.

## Qualità del ricampionamento

Un sample suonato a un'altra intonazione, o a una frequenza di campionamento diversa dalla sua, va letto tra i valori memorizzati. `Impostazioni › Audio › Qualità di ricampionamento` sceglie come, come fa l'impostazione di FL Studio: `Lineare a 2 punti` e `Hermite a 6 punti` sono le più leggere, le scelte `sinc` sono più pulite, e più punti significano meno aliasing alle intonazioni alte ma più CPU. Il valore predefinito, sinc a 24 punti, è quello di FL Studio. Da 64 punti in su il costo di CPU cresce molto in riproduzione.

L'impostazione vale per la riproduzione. Con `HQ per tutti i plugin` attivo, un'esportazione usa sinc a 32 punti, come fa il rendering di FL Studio. Con l'opzione disattivata, l'esportazione usa l'impostazione.

## Stem e tracce

![La finestra di esportazione impostata su FLAC con un file per insert del Mixer, nove file in tutto](/assets/img/wiki/export-flac-stems.webp)

`File` ha tre modalità stem:

- `Uno per insert del Mixer (stem)`: un file per ogni insert che riceve suono.
- `Uno per canale (stem)`: un file per ogni canale che suona.
- `Uno per canale, solo strumenti (senza mandate né bus)`.

Spunta `Anche il mix completo` per avere il mix accanto agli stem. La riga in basso mostra quanti file verranno scritti.

Quando il brano ha delle sezioni nella corsia delle sezioni, `Un file per sezione` lo taglia alle sezioni e dà a ogni file il nome della sua sezione. Con gli stem, ogni sezione ha il proprio set. Il pulsante accanto (all'inizio `Tutti`) apre l'elenco delle sezioni: togli la spunta a quelle che non vuoi come file. Le spunte si salvano con il progetto. Per scegliere tu i nomi, metti `$section` nel nome del file: `$section` da solo dà `Rain.wav` e `Door.wav`, e una seconda sezione chiamata Rain diventa `Rain 2.wav`. Con `Video (MP4)` spuntato, ogni sezione riceve anche il proprio video. Una sezione senza clip video non ne riceve, e il messaggio finale la nomina. Con `Coda` su `Lascia il resto`, il suono di una sezione risuona oltre la sua fine e il suo video continua altrettanto a lungo, dentro l'immagine della sezione successiva. Scegli `Taglia il resto` per un video che finisce esattamente con la sua sezione.

`File › Esporta › Tutte le tracce della Playlist` e `Tutti i gruppi di tracce della Playlist` scrivono un file per ogni traccia della Playlist o per ogni gruppo. Nel menu del Mixer, `Registrazione su disco › Renderizza le tracce armate in file WAV...` (`Alt+R`) apre la finestra di esportazione solo per gli insert armati.

## Convertire molti file in una volta

`Strumenti › Converti file audio...` trasforma file audio o intere cartelle in WAV, AIFF, FLAC, MP3, OGG o M4A, senza un progetto. M4A c'è solo su Windows e macOS.

1. Trascina file o cartelle sulla finestra, oppure usa `Aggiungi file...`.
2. Scegli il formato in `Converti in`, e se i nuovi file vanno `Accanto a ogni file sorgente` o `In una sola cartella`.
3. Fai clic su `Converti`.

I file di origine non vengono mai modificati, e nessun file esistente viene sostituito: in `Se il nome esiste` scegli tra `Aggiungi un numero` e `Salta il file`. `Mantieni tag, marker e loop` li porta con sé quando il nuovo formato può contenerli. `Livello`, `Silenzio agli estremi` e `Fade in e fade out` non cambiano nulla finché non li imposti.

Se un file non può essere convertito, l'elenco dice perché. Nel Browser, fai clic destro su un file o una cartella e scegli `Converti...`.

## Altre voci del menu Esporta

| Comando | Tasto | Cosa fa |
|---|---|---|
| `File MIDI...` | `Ctrl+Shift+M` | Scrive le note come file MIDI standard (`.mid`) |
| `Masterizza...` | `Ctrl+Alt+M` | Renderizza il progetto e lo masterizza a un obiettivo di loudness in LUFS, sul tuo computer |
| `Pacchetto di loop zippato...` | nessuno | Il progetto e ogni sample che usa in un unico `.zip`, come il pacchetto di loop zippato di FL Studio |
| `File di dati del progetto...` | nessuno | Copia tutti i file usati dal progetto in una cartella che scegli; il progetto continua a usare i propri file |
| `Progetto FL Studio...` | nessuno | Un `.flp`, o un pacchetto di loop zippato con ogni sample |
| `Set di Ableton Live (.als)...` | nessuno | Un set per Live 12 o Live 11 |
| `DAWproject (.dawproject)...` | nessuno | Un progetto per Bitwig Studio, Studio One, Cubase e altre app che leggono DAWproject |
| `Per altre app...` | nessuno | Una cartella con stem, file MIDI, un set di Live, un progetto FL Studio, il mixdown e un README, zippata se vuoi |
| `Ossa del progetto...` | nessuno | Preset e punteggi di canali ed effetti, in una cartella |

## Esportare verso FL Studio, Ableton Live e DAWproject

Il `.flp` è un progetto di FL Studio 2026. Sampler, clip audio, generatori ed effetti propri di FL Studio, plugin di terze parti, pattern, Playlist, Mixer e automazione passano con le loro impostazioni. Per le cose che FL Studio non ha, scegli tra `Renderizzarli in audio (suona uguale)` e `Usare il plugin FL più vicino (resta modificabile, può suonare diverso)`. Con la seconda scelta gli strumenti solo LYNX vengono tralasciati. I modulatori che seguono la posizione del brano diventano clip di automazione: un LFO sincronizzato diventa l'LFO di clip di FL Studio, e step, sorgenti casuali e macro diventano punti. Gli inseguitori, gli inviluppi, il keytrack e la velocity vengono tralasciati. Un report elenca cosa è stato renderizzato, sostituito o tralasciato. I dettagli sono in [Se vieni da FL Studio](/wiki/coming-from-fl-studio/).

Il `.als` contiene una traccia MIDI per canale, tracce audio, gruppi, return, mandate, rack e Drum Rack, plugin VST2 e VST3 con il loro stato, marker e automazione di volume, pan e tempo. Gli strumenti e gli effetti propri di LYNX SHARE non vengono convertiti, anche se le loro tracce e le loro note si conservano. Helix è l'eccezione: diventa il Wavetable di Live. L'automazione dei parametri degli effetti e i collegamenti da insert a insert vengono scartati. I dettagli sono in [Se vieni da Ableton Live](/wiki/coming-from-ableton/).

Il `.dawproject` contiene tracce, cartelle, clip, note, audio con i suoi marker di warp, automazione, tempo, marker, il mixer con i send e plugin VST3, VST2 e CLAP con il loro stato. Gli strumenti e gli effetti propri di LYNX SHARE vengono scritti in modo che LYNX SHARE possa riaprirli. La griglia di clip, gli altri arrangiamenti e alcuni dettagli per nota vengono lasciati fuori, e un report li elenca.

`File › Salva una copia come progetto FL Studio Mobile (.flm)...` scrive un `.flm` per FL Studio Mobile e copia i sample in una cartella `<name> Samples` accanto. Prima di salvare, una finestra elenca ciò che la copia perde, come per `File › Salva una copia per un LYNX precedente...`. Il `.flm` mantiene le note e i pattern (FL Studio Mobile ha un pattern per traccia), il tempo, i tempi per battuta, la tonalità e il set di accordi, i livelli, il panning, il mute e il solo del mixer e gli invii ai bus, gli strumenti propri di FL Studio Mobile (MiniSynth, SuperSaw, GMSynth e Transistor Bass, e il MiniSynth e il Transistor Bass di FL Studio), i sampler di batteria come drum kit, i Layer come rack con più strumenti, ogni effetto Pocket (FLM) con il suo mix e le clip audio con livello, panning, intonazione e inversione. Scrive anche il DW Sampler (con le sue zone) e 3x Osc, e clip di automazione del livello e del panning del mixer, degli effetti Pocket (FLM) e dei valori propri del DW Sampler e di GMSynth. Gli altri strumenti (per ora anche lo Slicer e il SoundFont Player di FL Studio Mobile) mantengono le loro note sul MiniSynth di FL Studio Mobile, mentre gli effetti senza modulo FLM e l'automazione di altri parametri, come le manopole proprie dei synth e i plugin di terze parti, restano fuori; tutto è elencato.

## Da sapere

- `Dither` è disattivato per MP3, OGG, M4A e WAV a 32 bit, e le opzioni di tempo e marker sono disattivate per ogni formato tranne WAV.
- Con `Selezione della Playlist` e nessuna selezione nella Playlist, viene renderizzato tutto il brano. La finestra ti avvisa.
- Se l'insert Master è in mute, la finestra avvisa che il file sarà silenzioso.
- `Video (MP4)` sotto `Salva anche` compare solo quando il progetto ha un video su una traccia attiva, e richiede FFmpeg. Scrive le tue tracce video come le mostra la finestra video, con il mix come audio: prima la traccia in alto, nero dove non c'è una clip. L'audio dei file video stessi resta fuori, come quando LYNX SHARE riproduce. Per usarlo, fai clic destro sulla clip e scegli `Estrai il suono in una clip audio`. Con `Brano (Playlist)` il video continua fino alla fine della sua ultima clip, in silenzio quando la musica è finita. Non viene scritto per un singolo pattern, per gli stem o in un'esportazione in tempo reale; la finestra lo dice accanto alla casella.
- `Renderizza attraverso l'hardware in tempo reale` compare solo quando il progetto ha un insert hardware attivo. Quell'esportazione dura quanto il brano.
- Sforamenti: i file a 16 e 24 bit e MP3, OGG e M4A tagliano al fondo scala (0 dBFS) ogni campione che lo supera, e può suonare aspro. Un WAV a 32 bit float conserva gli sforamenti, così si può abbassare in seguito senza danni. Vedi [Headroom e sforamenti](/wiki/mixer/#headroom-and-overs).
- Test di nullità: due esportazioni dello stesso progetto sono identiche, campione per campione. Fruity Reeverb 2 aggiunge una costante di 10⁻²⁰ (circa −400 dB) dentro la sua vasca perché la coda non rallenti la CPU (numeri denormali), quindi in una parte silenziosa un test di nullità contro un altro rendering può mostrare un residuo così piccolo. È molto al di sotto di qualsiasi cosa un file possa contenere.
- Render to audio, dove un insert viene bounciato in una clip audio, in questa versione suona circa 5 dB più forte dell'insert che sostituisce.
- Per spostare un progetto su un altro computer, `File › Raccogli tutto e salva` copia nella cartella del progetto i sample e le registrazioni che stanno fuori (`File › Raccogli e salva sempre` lo fa a ogni salvataggio), e `File › Esporta › Pacchetto di loop zippato...` mette il progetto e tutti i file che usa in un unico `.zip`.

## Correlati

- [Formati di file](/wiki/file-formats/)
- [Riga di comando](/wiki/command-line/)
- [Se vieni da FL Studio](/wiki/coming-from-fl-studio/)
- [Se vieni da Ableton Live](/wiki/coming-from-ableton/)
- [Mixer](/wiki/mixer/)
