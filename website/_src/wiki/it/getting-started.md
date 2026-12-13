---
source: a82c560f81
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE è una DAW gratuita e open source per Windows, macOS e Linux con tre layout in un solo programma. Quello predefinito è il flusso di lavoro di FL Studio: programmi i pattern nel Channel Rack e nel Piano Roll, li arrangi nella Playlist e li mixi nel Mixer. Il Clip-launch layout lancia clip e scene da una griglia, nello stile di Ableton Live, e il Simple layout unisce lo stile accessibile a finestra unica di BandLab al modo di lavorare di FL Studio Mobile. `Vista › Stile del layout` passa dall'uno all'altro in qualsiasi momento. Apre i progetti di FL Studio (`.flp`), i set di Ableton Live (`.als`), i progetti di FL Studio Mobile (`.flm`), i file DAWproject, i progetti GarageBand e BandLab e i moduli tracker, esporta `.flp`, `.als`, `.dawproject` e `.flm`, e salva nel suo formato `.lynx`.

È in versione beta. Aspettati dei bug e salva spesso.

## Metterlo in funzione

1. Controlla la tabella qui sotto per vedere che il tuo sistema sia supportato.
2. Scaricalo e installalo. [Installazione](/wiki/install/) ha i passaggi per ogni sistema.
3. Avvialo. Una scheda di benvenuto chiede da dove vieni e apre con un clic il layout corrispondente. Imposta anche la lingua, prova il suono e chiede se cercare gli aggiornamenti, mentre le cartelle dei plugin vengono scansionate in background. `Altre impostazioni (driver audio, cartelle dei plugin)...` apre la configurazione guidata completa, disponibile anche in `Opzioni › Configurazione guidata (lingua, audio, cartelle dei plugin)...`.
4. Se non senti nulla, vai a [Configurazione audio](/wiki/audio-setup/).
5. Leggi [Un giro della finestra](/wiki/tour/), poi fai [La tua prima canzone](/wiki/first-song/).

## Cosa ti serve

| Sistema | Requisito |
|---|---|
| Windows | Windows 10 o 11, 64 bit |
| macOS | macOS 11 Big Sur o successivo, Intel o Apple silicon |
| Linux | x86_64 o arm64 con glibc 2.35 o successiva (Ubuntu 22.04+, Debian 12+, Fedora 36+, Arch o Manjaro aggiornati; arm64 anche su un Raspberry Pi 4 o 5 con un sistema a 64 bit), X11 o XWayland |

Non ti serve un'interfaccia audio. LYNX SHARE suona attraverso il dispositivo audio che il tuo sistema usa già. Non ti serve nemmeno FL Studio. Se è installato sullo stesso computer, LYNX SHARE ne trova i sample e usa gli stessi file di plugin per i progetti `.flp`.

I plugin di terze parti sono facoltativi. LYNX SHARE ha i suoi strumenti ed effetti, elencati nel [catalogo](/instruments-and-effects/).

## Salvare il lavoro

`Ctrl+S` salva, `Ctrl+Shift+S` salva con un nuovo nome e `Ctrl+Alt+S` salva una nuova versione (Song_2, Song_3 e così via); nel Pattern layout lo fa anche `Ctrl+N`, come in FL Studio. C'è un salvataggio automatico, raggiungibile da `File › Apri cartella dei salvataggi automatici` e `File › Ripristina l'ultimo backup...`.

`File › Nuovo da modello` ha quattro punti di partenza: Empty, Basic beat, Trap with 808 e House.

## Il progetto demo

L'installer e lo zip per Windows, il `.dmg` per macOS e il `.tar.gz` per Linux includono un progetto demo, `Demo.lynx`. Aprilo con `File › Apri...` (`Ctrl+O`). Su Windows si trova nella cartella di installazione, accanto a `LYNX.exe`.

Puoi anche generarlo da un terminale. Vedi [Riga di comando](/wiki/command-line/).

```
LYNX.exe --showcase out.lynx
```

## Dove andare dopo

| Se vuoi | Leggi |
|---|---|
| Scegliere un layout | [Layout](/wiki/layouts/), [Simple layout](/wiki/simple-layout/) |
| Imparare ogni finestra | [Channel Rack](/wiki/channel-rack/), [Piano Roll](/wiki/piano-roll/), [Playlist](/wiki/playlist/), [Mixer](/wiki/mixer/), [Browser](/wiki/browser/) |
| Aprire un progetto di un altro programma | [Se vieni da FL Studio](/wiki/coming-from-fl-studio/), [Se vieni da Ableton Live](/wiki/coming-from-ableton/) |
| Usare i tuoi plugin VST, CLAP, LV2 o AU | [Plugin](/wiki/plugins/) |
| Cercare un tasto | [Scorciatoie](/wiki/shortcuts/) |
| Risolvere un problema | [Risoluzione dei problemi](/wiki/troubleshooting/) e le [FAQ](/faq/) |

## Da sapere

- Il file del programma si chiama `LYNX.exe` su Windows e `LYNX` su macOS e Linux. Anche la cartella delle impostazioni si chiama `LYNX`.
- Su Windows e macOS il primo avvio può mostrare un avviso di sistema, perché la build per Windows non è ancora firmata e quella per macOS non è notarizzata. [Installazione](/wiki/install/) spiega su cosa fare clic.
- L'interfaccia è in inglese di default su un sistema la cui lingua LYNX SHARE non ha. Puoi cambiarla in `Opzioni › Impostazioni generali...`. Una nuova lingua si applica dopo un riavvio.
- I pacchetti FLEX nei progetti di FL Studio sono cifrati e non vengono mai aperti. Quei canali ricevono una patch di synth scelta in base al nome del preset.

## Correlati

- [Installazione](/wiki/install/)
- [Configurazione audio](/wiki/audio-setup/)
- [Un giro della finestra](/wiki/tour/)
- [La tua prima canzone](/wiki/first-song/)
- [Download](/download/)
- [Demo e contenuti integrati](/wiki/demo-content/)
- [Consigli sulle prestazioni](/wiki/performance-tips/)
