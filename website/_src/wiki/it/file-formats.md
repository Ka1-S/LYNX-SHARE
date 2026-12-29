---
source: d9c02627e2
review: machine-translated parts (.agr and .scr rows, round 190zx), native review due in 0.1.36; export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE salva i progetti come file `.lynx`. Apre anche i progetti di altri programmi, carica i comuni file audio ed esporta audio, MIDI e progetti per altri programmi. La tabella elenca ogni formato della 0.1.33 alpha.

Un progetto aperto dal formato di un altro programma è un'importazione. `File › Salva` chiede allora dove scrivere un file `.lynx`, e il file originale non viene mai modificato.

## Aprire un progetto di un altro programma

1. Scegli `File › Apri...` (`Ctrl+O`).
2. Seleziona un file `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.mmp`, `.mmpz`, `.mid`, `.zip` o un modulo tracker (`.mod`, `.xm`, `.s3m`, `.it`).
3. Scegli `Aiuto › Ultimo report di importazione del progetto` per leggere cosa è stato approssimato o tralasciato.
4. Scegli `File › Salva` e seleziona dove scrivere il file `.lynx`.

## Formati

| Formato | Apri | Salva / Esporta | Note |
|---|---|---|---|
| `.lynx` | `File › Apri...` | `File › Salva`, con salvataggio automatico | Il formato di progetto di LYNX SHARE (JSON). `File › Salva una copia per un LYNX precedente...` scrive una copia che 0.1.27, 0.1.28, 0.1.29, 0.1.30, 0.1.31 o 0.1.32 apre, ed elenca ciò che quella versione non può conservare |
| `.zip` | `File › Apri...` lo estrae in una cartella e apre il progetto al suo interno | `File › Esporta › Pacchetto di loop zippato...` | Apre anche il pacchetto di loop zippato di FL Studio |
| `.lynxpack` | Si apre dopo un riepilogo. Una parte viene unita al progetto dell'host | `File › Sessione online › Invia progetto...` | Un progetto o una parte inviati in una [sessione online](/wiki/online-sessions/). Le parti con plugin di terze parti viaggiano come render audio più le impostazioni del plugin |
| `.flp` | `File › Apri...` | `File › Esporta › Progetto FL Studio...`, un progetto FL Studio 2026 o un pacchetto di loop zippato | I plugin nativi suonano su motori ricreati con diversi gradi di esattezza. I pacchetti FLEX non vengono mai aperti. In esportazione, gli strumenti e gli effetti solo LYNX vengono renderizzati in audio o sostituiti con il plugin FL più vicino, e i modulatori vengono tralasciati. Vedi [Se vieni da FL Studio](/wiki/coming-from-fl-studio/) |
| `.flm` | `File › Apri...` | `File › Salva una copia come progetto FL Studio Mobile (.flm)...` | Progetto di FL Studio Mobile. Parziale: gli strumenti diversi da MiniSynth, Transistor Bass, 3x Osc, GMSynth, SuperSaw, DW Sampler, lo Slicer e DirectWave suonano con il synth integrato. L'esportazione è una copia: mantiene le note, il tempo, il mixer, gli strumenti propri di FL Studio Mobile, il DW Sampler, 3x Osc, i drum kit, gli effetti e l'automazione di livello del mixer, panning, effetti, DW Sampler e GMSynth, con i sample accanto. Nella copia gli altri strumenti mantengono le loro note sul MiniSynth, mentre gli effetti senza modulo FLM e l'automazione di altri parametri (le manopole proprie dei synth, i plugin di terze parti) restano fuori; una finestra elenca tutto prima di salvare. |
| `.als` | `File › Apri...`, set di Live 11 e 12 | `File › Esporta › Set di Ableton Live (.als)...`, per Live 12 o Live 11 | In importazione, i dispositivi di Live senza equivalente in LYNX SHARE vengono scartati. In esportazione, gli strumenti e gli effetti propri di LYNX SHARE non vengono convertiti (Helix diventa Wavetable), e l'automazione dei parametri degli effetti e i collegamenti da insert a insert vengono scartati. Vedi [Se vieni da Ableton Live](/wiki/coming-from-ableton/) |
| `.dawproject` | `File › Apri...` | `File › Esporta › DAWproject (.dawproject)...` | Il formato di scambio aperto di Bitwig, Studio One, Cubase e altre app: tracce, cartelle, clip, note, audio con i suoi marker di warp, automazione, tempo, marker, il mixer con i send e plugin VST3, VST2 e CLAP con il loro stato. Gli effetti di note e le espressioni MIDI vengono lasciati fuori in importazione; la griglia di clip, gli altri arrangiamenti e alcuni dettagli per nota in esportazione. In entrambe le direzioni viene elencato ciò che è stato lasciato fuori |
| `.band` | `File › Apri...` (il pacchetto, il suo file `projectData` o uno zip di esso) | No | Progetto GarageBand 10 o GarageBand per iOS, come tracce del flusso semplice. Parziale: le tracce di strumento suonano con il synth e la batteria integrati, tranne gli strumenti Sampler creati in GarageBand per iOS. I progetti di GarageBand 11 e precedenti non sono leggibili |
| `.blx` | `File › Apri...`, o la sua cartella con l'importazione `Cartella...` del flusso semplice | No | Progetto BandLab scaricato da Cakewalk o Sonar, come tracce del flusso semplice con regioni, tempo, tonalità, il mix, l'automazione di volume e pan e gli effetti comuni. Parziale: i suoni di strumento di BandLab e gli altri pedali sono elencati nel report di importazione |
| `.mmp`, `.mmpz` | `File › Apri...`, un trascinamento sulla finestra o un doppio clic nel Browser | No | Progetto LMMS 1.2 e 1.3: tracce del Song Editor con i loro pattern, l'editor Beat/Bassline (Pattern) come pattern, tracce di campioni, automazione di volume, pan, pitch, livelli del mixer e tempo, e il mixer FX con i suoi send. TripleOscillator suona su 3x Osc, AudioFileProcessor sul Sampler, Kicker su LYNX Kick e Sf2 Player su LYNX Soundfont. Parziale: gli altri strumenti diventano canali Sampler vuoti, e gli effetti LADSPA, la maggior parte degli effetti LMMS, i campioni DrumSynth e i controller sono elencati nel report di importazione |
| `.mid`, `.midi` | `File › Apri...` crea un nuovo progetto. `File › Importa › File MIDI...` e il Piano Roll importano in quello corrente | `File › Esporta › File MIDI...` (`Ctrl+Shift+M`) | |
| `.mod`, `.xm`, `.s3m`, `.it` | `File › Apri...` | No | Moduli tracker (ProTracker, FastTracker 2, Scream Tracker 3, Impulse Tracker). Gli strumenti diventano canali Sampler con i loro campioni, il brano diventa clip di pattern con i suoi cambi di tempo, e `Vista › Tracker` modifica le note. Parziale: effetti come slide, vibrato e arpeggi, inviluppi e cambi di volume su una nota che suona sono elencati nel rapporto di importazione |
| `.wav` | Come sample o come clip audio. I suoi cue point e le sue regioni appaiono come bandierine sulla clip, e `Copia i marker del file nella Playlist` nel menu della clip li trasforma in marcatori del brano | `File › Esporta › File Wave...`, 16 bit, 24 bit o 32 bit float | Dither, informazioni di tempo, marcatori di loop e marcatori della Playlist opzionali |
| `.mp3` | Come sample o come clip audio | `File › Esporta › File MP3...` | Bitrate costante, o variabile (VBR, qualità da 0 a 9) |
| `.ogg` | Come sample o come clip audio | `File › Esporta › File OGG...` | |
| `.flac` | Come sample o come clip audio | `File › Esporta › File FLAC...`, compressione da 0 a 8 | Senza perdita a ogni livello |
| `.aif`, `.aiff` | Come sample o come clip audio | `File › Esporta › File AIFF...`, 16 bit o 24 bit | |
| `.m4a`, `.aac` | Come sample o come clip audio | `File › Esporta › File M4A...` (`.m4a`) | AAC (e Apple Lossless in `.m4a`). Aperto con il decoder del sistema su Windows e macOS; su Linux con ffmpeg, se è installato (altrimenti LYNX SHARE spiega come installarlo). Elencato nel Browser come gli altri sample. Esportazione: AAC con l'encoder del sistema su Windows e macOS; non offerto su Linux |
| `.wv` | Come sample | No | Sample WavPack, come distribuiti nei pacchetti di FL Studio |
| `.opus`, `.webm`, `.weba`, `.mka` | Come sample o clip audio | No | Opus (Ogg Opus, anche dentro `.ogg`) e audio WebM / Matroska con Opus o Vorbis, letti da LYNX SHARE stesso su ogni sistema (senza ffmpeg). Un `.webm` o `.mkv` con una traccia video si apre invece come video |
| `.sf2`, `.sf3` | Suonati da LYNX Soundfont. Un preset si apre anche come programma DirectWave: `Apri in DirectWave` o `Invia al DirectWave selezionato` nel Browser, o `Apri programma / bank...` di DirectWave | No | SoundFont. Come programma DirectWave, zone, loop, accordatura, inviluppo del volume, filtro, inviluppo di modulazione e vibrato vengono riportati sui controlli di DirectWave |
| `.sfz` | Doppio clic nel Browser, un trascinamento sul Channel Rack, o `Apri programma / bank...` di DirectWave | No | Strumenti SFZ con i sample che il file nomina (suonati da LYNX Soundfont) |
| `.dwp`, `.dwb` | Doppio clic nel Browser, un trascinamento sul Channel Rack, o `Apri programma / bank...` di DirectWave | Salvataggio di programmi e banchi di DirectWave | Programmi e banchi di DirectWave. I sample vengono cercati dove li cerca DirectWave |
| `.gig` | Come canale DirectWave | No | Strumenti GigaStudio: livelli di velocity, round robin, sample di release, keyswitch, loop, accordatura, inviluppo dell'ampli e sample compressi. Filtri, LFO e crossfade sono elencati nel report di importazione |
| `.nki` | Come canale DirectWave, o `Apri programma / bank...` di DirectWave | No | Strumenti Kontakt non protetti (da Kontakt 1 a 8): zone, loop, accordatura, round robin, gruppi di release e di keyswitch. Uno strumento con script porta i suoi sample e la sua mappatura. Le librerie protette vengono rifiutate e mai decifrate: per quelle, carica Kontakt come plugin |
| `.exs` | Doppio clic nel Browser, un trascinamento sul Channel Rack, o `Apri programma / bank...` di DirectWave | No | Strumenti EXS24 / Sampler di Logic |
| `.dspreset` | Doppio clic nel Browser, un trascinamento sul Channel Rack, o `Apri programma / bank...` di DirectWave | No | Preset di Decent Sampler |
| `.ncw` | Come sample o come clip audio | No | Sample compressi di Kontakt |
| `.fst` | Dal Browser | No | Preset di un plugin nativo di FL Studio. Solo per i plugin per cui LYNX SHARE ha un motore |
| `.fsc` | Piano Roll ed editor degli eventi | Piano Roll ed editor degli eventi | File di partitura e automazione di FL Studio |
| `.agr` | `Importa un file groove...` del Groove Pool | No | File di groove di Ableton Live: tempi e accenti delle note del modello, Base, Quantize, Timing, Random e Velocity. Il Groove Pool di un set di Live arriva con il `.als` |
| `.scr` | Elencato sotto `Layout` nel menu della tastiera del PC, dalla cartella `Typing to piano` di FL Studio e da quella di LYNX SHARE | No | Layout della tastiera del PC di FL Studio. Parziale: vengono lette le note dei tasti e i tasti bloccati |
| `.lynxpreset`, `.fxp`, `.fxb`, `.vstpreset` | `Carica file di preset...` nel menu dei preset di un plugin ospitato | `Salva preset...` e `Esporta file di preset...` | Preset dei plugin di terze parti. `.fxp` e `.fxb` sono per i plugin VST2 e `.vstpreset` per i plugin VST3, e solo mentre il plugin gira dentro LYNX SHARE |
| File video | `File › Importa › File video...` mette un video nella Playlist | `Video (MP4)` sotto `Salva anche` nella finestra di esportazione | L'importazione usa i decoder di sistema su Windows e macOS, e richiede FFmpeg su Linux. L'esportazione richiede FFmpeg |

## Altre esportazioni

| Comando | Cosa fa |
|---|---|
| Opzione `File` della finestra di esportazione | Stem: un file per ogni insert del Mixer, per ogni canale, o per ogni canale con solo gli strumenti |
| `Uscite hardware, un canale ciascuna (LYNX)` nella casella `Canali` della finestra di esportazione | Un unico file con un canale per ogni uscita del dispositivo audio, così come le caselle di uscita del Mixer vi mandano gli insert (bed 5.1 o 7.1, stem per un set dal vivo). WAV o AIFF; FLAC fino a 8 canali |
| `File › Esporta › Tutte le tracce della Playlist` | Un file per ogni traccia della Playlist |
| `File › Esporta › Tutti i gruppi di tracce della Playlist` | Un file per ogni gruppo di tracce |
| `File › Esporta › Masterizza...` | Renderizza il progetto e lo masterizza a un obiettivo di loudness, sul tuo computer |
| `File › Esporta › Per altre app...` | Una cartella con stem, file MIDI, un set di Ableton Live, un progetto FL Studio, il mixdown e un README, zippata se vuoi |
| `File › Esporta › Ossa del progetto...` | Scrive in una cartella preset e partiture di canali ed effetti |

La finestra di esportazione renderizza il brano, il pattern corrente o la selezione della Playlist.

## Dalla riga di comando

Su Windows il programma è `LYNX.exe`. Su macOS e Linux è `LYNX`.

```
LYNX.exe project.lynx                       open a project (any file File › Open takes)
LYNX.exe --export project.flp out.flac      render the song (wav, flac, ogg, mp3, aif; m4a on Windows and macOS)
LYNX.exe --stems project.flp base.wav       one WAV per mixer insert that has sound
LYNX.exe --export-flp project.lynx out.flp  write an FL Studio project
```

`--export`, `--stems` e `--export-flp` accettano come input anche un `.als`.

## Da sapere

- I file audio più lunghi di 30 secondi vengono letti in streaming da una cache su disco.
- Un `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx` o `.mmp` / `.mmpz` non viene mai scritto quando salvi. I comandi di esportazione scrivono file nuovi.
- I file `.wv`, `.opus`, `.webm`, `.weba` e `.mka` sono di sola lettura.
- Uno `.zip` viene prima estratto in una cartella, poi si apre il progetto al suo interno.
- I file `.bwproject` di Bitwig Studio non si aprono. Esporta un DAWproject da Bitwig e apri quello, e per tornare indietro usa `File › Esporta › DAWproject (.dawproject)...`.

## Correlati

- [Importare progetti](/wiki/importing-projects/)
- [Esportazione](/wiki/exporting/)
- [Riga di comando](/wiki/command-line/)
- [Se vieni da FL Studio](/wiki/coming-from-fl-studio/)
- [Se vieni da Ableton Live](/wiki/coming-from-ableton/)
