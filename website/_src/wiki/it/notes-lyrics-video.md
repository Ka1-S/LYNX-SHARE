---
source: 34e958171d
review: machine-translated, native review due in 0.1.36 (round 190zc-D); export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE conserva testo e immagini insieme al brano: le tue note, il testo del brano e un video su cui lavorare. Tutto viene salvato nel progetto.

## Note

Apri la finestra delle note dal menu `Vista`. La casella in alto sceglie a cosa appartengono le note: `Questo progetto`, la traccia selezionata della Playlist, l'insert selezionato del Mixer, l'ultimo marcatore sulla testina o prima, o la clip selezionata della Playlist. Il testo segue la selezione, così ogni traccia, insert, marcatore e clip conserva le proprie note.

- `Aggancia` mette la finestra accanto alla Playlist, e `Sgancia` la riapre in una finestra propria.
- Le note del progetto sono lo stesso testo del pannello dei testi e dei commenti del progetto. In un `.flp` sono i commenti di FL Studio.

## Testi

`Vista › Testo` apre un pannello per il testo del brano, con sezioni e un conteggio delle parole. Nel layout Simple lo apre il pulsante `Testo` nella barra del titolo della timeline. Tienilo aperto mentre registri per avere il testo davanti.

## Video

1. Scegli `File › Importa › File video...`. Il video va su una traccia video della Playlist.
2. Fai clic destro sull'intestazione della traccia video e scegli `Apri la finestra video`, oppure scegli `Finestra video` nel menu `Vista`. L'immagine scorre a tempo con il brano e segue la posizione di riproduzione quando la trascini.
3. Fai clic destro sulla clip video per `Estrai il suono in una clip audio`, o trascina i suoi bordi per accorciarla. `Alt` durante il trascinamento esce dalla griglia dei fotogrammi.

Sotto l'immagine ci sono un fotogramma indietro, riproduci / ferma e un fotogramma avanti, il timecode e il numero del fotogramma. Le frecce sinistra e destra si spostano di un fotogramma mentre la finestra video ha il focus, e la barra spaziatrice riproduce come nella finestra principale. Il numero conta i fotogrammi dall'inizio del brano alla frequenza del progetto, anche dove il timecode drop-frame salta dei numeri.

Fai clic destro nella finestra video per `Mantieni le proporzioni`, `Sempre in primo piano`, `Schermo intero` e `Timecode sovrimpresso`. La finestra torna con le sue dimensioni e al suo posto quando riapri il progetto.

L'importazione usa i decoder del sistema su Windows e macOS, e richiede FFmpeg su Linux. Per riscrivere il video con il tuo mix, spunta `Video (MP4)` sotto `Salva anche` nella finestra di esportazione. Serve FFmpeg su ogni sistema. Vedi [Esportazione](/wiki/exporting/) e [Risoluzione dei problemi](/wiki/troubleshooting/).

## Correlati

- [Layout](/wiki/layouts/)
- [Formati di file](/wiki/file-formats/)
- [Se vieni da BandLab, FL Studio Mobile o GarageBand](/wiki/coming-from-bandlab/)
