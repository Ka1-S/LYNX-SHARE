---
source: 87922c9b71
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Il Clip-launch layout: una griglia di clip con le scene accanto alla Playlist](/assets/img/cliplaunch.webp)

LYNX SHARE parte nel Pattern layout: un Channel Rack, i pattern e una Playlist. Il Clip-launch layout è facoltativo e aggiunge una griglia di clip con le scene accanto alla Playlist. LYNX SHARE legge e scrive i set `.als`. Non è affiliato ad Ableton.

Questa pagina è anche per chi usa Bitwig Studio: la griglia di clip funziona allo stesso modo, e i file DAWproject di Bitwig (`.dawproject`) si aprono con `File › Apri...` e si scrivono con `File › Esporta › DAWproject (.dawproject)...`.

## I tuoi primi passi

1. **Scegli il layout.** La prima volta che LYNX SHARE si avvia, una scheda di benvenuto chiede da dove vieni. Clicca `Ableton Live o Bitwig`: si apre il Clip-launch layout. Più tardi, `Vista › Stile del layout › Flusso a lancio di clip` passa ad esso in qualsiasi momento.
2. **Riempi uno slot.** Trascina un sample o un pattern dal Browser in uno slot, oppure clicca con il tasto destro su uno slot vuoto e scegli `Metti un pattern qui`.
3. **Lancia.** Clicca il triangolo a sinistra di una clip, oppure il triangolo di una scena nella colonna `Scene` per lanciare l'intera riga. Oppure apri uno dei tuoi set `.als` (sotto).

Cosa cambia rispetto a Live:

- La Playlist è l'arrangiamento, e le sue tracce sono le colonne della griglia. Una traccia che ha lanciato una clip resta sulla griglia finché non premi `Torna alla Playlist`.
- I tasti seguono FL Studio fuori dalla griglia. `Ctrl+Z` annulla un passo e, premuto di nuovo, lo ripete.
- Solo alcuni dispositivi propri di Live vengono convertiti (vedi Da sapere). I plugin di terze parti arrivano con il loro stato.
- Il Pattern layout, il modo di lavorare di FL Studio con un Channel Rack e i pattern, lavora sullo stesso progetto.

## Aprire un set di Live

1. Scegli `File › Apri...` (`Ctrl+O`) e seleziona il file `.als`. Vengono letti i set salvati da Live 11 e Live 12.
2. Scegli `Vista › Stile del layout › Flusso a lancio di clip` per lavorare con la griglia di clip, dove vanno le clip Session e le scene del set.
3. Usa l'interruttore `Grid / Both / Song` nella barra del titolo della Playlist per mostrare la griglia, la Playlist o entrambe.
4. Scegli `File › Salva`. Ti chiede dove scrivere un file `.lynx`. Il file `.als` non viene modificato.

`Vista › Stile del layout › Flusso a pattern (predefinito)` torna indietro. La stessa scelta è in `Opzioni › Impostazioni generali...`. I pattern e il Channel Rack restano disponibili in entrambi i layout.

## Cosa corrisponde a cosa

| In Live | In LYNX SHARE |
|---|---|
| Vista Session | La griglia di clip del Clip-launch layout |
| Vista Arrangement | La Playlist |
| Tracce | Le tracce della Playlist, che sono le colonne della griglia di clip |
| Scene | Scene, le righe della griglia di clip. Una scena può impostare il tempo quando viene lanciata |
| Quantizzazione di lancio | `Globale`, `Nessuno`, da 8 battute a 1 battuta, o un valore di nota da 1/2 a 1/32, per clip se vuoi |
| Modalità di lancio | `Trigger`, `Gate`, `Alterna` e `Ripetizioni` |
| Follow action | Action A e Action B con una probabilità per ciascuna |
| Pulsanti di stop delle clip | Uno slot vuoto può avere un pulsante di stop |
| Back to Arrangement | `Torna alla Playlist` |
| Modalità di warp | `Beat`, `Toni`, `Texture`, `Re-Pitch`, `Complesso` e `Complex Pro` nella vista clip del Clip-launch layout; vedi [Modalità stretch e warp](/wiki/stretch-and-warp-modes/) |
| Simpler, Sampler e drum rack | I sampler di LYNX SHARE |
| Set `.als` | File di progetto `.lynx` |

## La griglia di clip

Uno slot contiene una clip di pattern o una clip audio.

- Una traccia suona una clip alla volta. Una clip lanciata sostituisce quella che sta suonando.
- Un lancio aspetta il prossimo step della quantizzazione di lancio.
- `Legato` fa partire la nuova clip dalla posizione raggiunta da quella sostituita. `Loop` si imposta per clip.
- Le scene si possono inserire, eliminare e rinominare.
- Una traccia che ha lanciato una clip resta muta nella Playlist finché non premi `Torna alla Playlist`. Un'opzione restituisce le tracce quando il trasporto si ferma.

Le follow action vengono eseguite dopo un certo numero di battute o di passaggi della clip. Le azioni sono `Nessuna azione`, `Stop`, `Riproduci di nuovo`, `Precedente`, `Succ.`, `Primo`, `Ultimo`, `Qualsiasi` e `Altro`. Un interruttore attiva o disattiva le follow action per l'intera griglia.

Seleziona più clip e scegli `Crea catena di azioni successive` nel loro menu (`Ctrl+Shift+Enter`), come in Live: ogni clip suona una volta e passa alla successiva, e l'ultima torna alla prima. L'audio rilasciato nella griglia o nella Playlist del Clip-launch layout viene adattato al tempo del progetto (`L'audio trascinato nel layout Clip-launch segue il tempo` negli extra di LYNX).

## Cosa si importa da un .als

- Tracce MIDI, audio, di gruppo e di ritorno, tempo, indicazione di tempo, locator, il loop, impostazioni del mixer (volume, pan, mute, solo, mandate) e la loro automazione.
- Plugin VST2 e VST3 con il loro stato, se lo stesso plugin è installato. Vedi [Plugin di terze parti](/wiki/plugins/).
- Clip Session e scene, nella griglia di clip, con modalità di lancio, quantizzazione, legato, loop, follow action e pulsanti di stop. Per metterle invece sulla Playlist, una sezione per scena, cambia `Clip di sessione dei set di Live` in `Opzioni › Impostazioni generali...`.
- Gli inviluppi delle clip MIDI (l'automazione delle clip di Live), come corsie di eventi del pattern della clip. Gli inviluppi dei dispositivi che non vengono convertiti sono elencati nel report.
- Le note fuori dai bordi di una clip. Una clip che suona una volta sola le conserva, così tornano quando sposti i suoi bordi e quando il set viene esportato di nuovo.
- Marker di warp.

## Esportare un .als

1. Scegli `File › Esporta › Set di Ableton Live (.als)...`.
2. In `Salva per`, scegli `Live 12` o `Live 11 (si apre anche in Live 12)`.
3. In `Campioni`, copiali nella cartella di progetto del set oppure fai riferimento a dove si trovano.
4. Scegli una cartella. Il set viene salvato come `<name> Project/<name>.als`.

| Scritto | Non scritto |
|---|---|
| Una traccia MIDI per canale, con le sue note come clip MIDI | Gli strumenti e gli effetti propri di LYNX SHARE, tranne Helix, che diventa Wavetable. Le loro tracce e note vengono conservate |
| Tracce audio con stretch, trasposizione, gain, dissolvenze e modalità di warp | L'automazione dei parametri degli effetti |
| Gruppi, ritorni e mandate | I collegamenti da insert a insert |
| Plugin VST2 e VST3 con il loro stato | |
| Marker e automazione di volume, pan e tempo | |
| Inviluppi delle clip MIDI del volume, del pan e delle mandate della traccia | |
| La griglia di clip come clip Session e scene, rack e Drum Rack | |

Un report dopo l'esportazione elenca ciò che è stato lasciato fuori.

## I dispositivi di Live e in cosa diventano

Quando apri un set `.als`, ogni dispositivo di Live viene cercato in questa tabella. Le impostazioni e l'automazione del dispositivo passano dove la tabella lo dice; il report di importazione elenca tutto ciò che è stato lasciato fuori.

| Dispositivo di Live | Diventa in LYNX SHARE |
|---|---|
| Simpler, Sampler | Un canale Sampler, con le sue zone, i suoi inviluppi, il filtro e il loop |
| Drum Rack, Instrument Rack, Audio Effect Rack | Il Drum Rack, l'Instrument Rack e l'Audio Effect Rack, con catene e macro |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | Il Synth integrato |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3 bande) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay, Echo | Echoform |
| Grain Delay | Echoform in modalità Pitch |
| Reverb | Atrium |
| Hybrid Reverb | Un Audio Effect Rack costruito con Atrium (Halo per Shimmer), Fruity Convolver, Facet EQ e Utility |
| Compressor | Crest Compressor (Sentry Gate in modalità Expand) |
| Glue Compressor | Crest Compressor, stile Bus |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (approssimato) |
| Cabinet | Facet EQ (approssimato) |
| Pedal, Dynamic Tube | Ember Saturator (approssimato) |
| Drum Buss | Anvil Bus |
| Roar | Un Audio Effect Rack costruito con Ember Saturator o Lo-fi, Filter, Facet EQ, Crest Compressor e Utility |
| Auto Filter, Auto Filter Legacy | Filter, con un Peak Controller per il suo LFO o envelope follower |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (approssimato) |
| Auto Pan Legacy | Auto-pan, quando è usato come panner |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger o Orbit (Doubler), secondo la modalità |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | Un Edison vuoto, oppure un Utility in mute |
| Arpeggiator | L'arpeggiatore del canale |
| Chord, Pitch, Velocity, Note Length | Scritti nelle note delle clip |
| MIDI Effect Rack | I suoi dispositivi come sulla traccia, oppure scritti nelle note |
| Plugin VST, VST3 e AU | Lo stesso plugin, con il suo stato salvato |

Questi dispositivi di Live non hanno ancora un equivalente. Vengono scartati e il report di importazione li elenca: Analog, Electric, Tension, Collision, Impulse, Drum Sampler, External Instrument, Beat Repeat, Vocoder, Auto Shift, Shifter, Resonators, Redux Legacy, Filter Delay, Tuner, External Audio Effect, i vecchi Phaser, Flanger e Frequency Shifter, gli effetti MIDI Scale, Random e CC Control, e i dispositivi Max for Live. Uno strumento scartato lascia la sua traccia con il Synth integrato, così le note suonano comunque.

## Da sapere

- Molti dispositivi propri di Live arrivano come quelli di LYNX SHARE, con le loro impostazioni e la loro automazione: EQ Eight, EQ Three, Channel EQ, Compressor, Glue Compressor, Multiband Dynamics, Limiter, Gate, Utility, Reverb, Hybrid Reverb, Delay, Echo, Grain Delay, Auto Filter, Saturator, Overdrive, Roar, Erosion, Vinyl Distortion, Corpus, Chorus-Ensemble, Redux, Auto Pan, Drum Buss, Spectral Time, Spectral Resonator, Looper, Simpler, Sampler, Drift, Operator, Wavetable e Meld, e, in modo approssimato, Amp, Cabinet, Pedal, Dynamic Tube, Auto Pan-Tremolo e Phaser-Flanger. Gli altri vengono scartati ed elencati nel report di importazione.
- I Rack di strumenti e di effetti audio arrivano con le loro catene, zone e macro, e un Drum Rack diventa il Drum Rack di LYNX SHARE. L'Arpeggiator di Live diventa l'arpeggiatore del canale. Pitch, Velocity, Chord, Note Length e i MIDI Effect Rack vengono scritti nelle note.
- Il report di importazione elenca ciò che è stato lasciato fuori.
- Nella Device View un rack mostra in linea i dispositivi delle sue catene, e la modalità Macro Map (i pulsanti `Map` del rack) assegna a una macro un parametro di un dispositivo, come in Live.
- Il Session mixer ha l'interruttore Solo / Cue di Live, con una `Cue Out` per le tue cuffie e un `Volume preascolto`.
- Live taglia le clip audio che si sovrappongono in un set esportato.
- I marker di warp di un set di Live vengono conservati all'importazione e riscritti all'esportazione.

## Correlati

- [Playlist](/wiki/playlist/)
- [Layout](/wiki/layouts/)
- [Importare progetti](/wiki/importing-projects/)
- [Formati di file](/wiki/file-formats/)
- [Due flussi di lavoro in un solo programma](/why/#workflows)
- [Impara: i tutorial](/learn/)
