---
source: 70af28b5b5
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
L'editor audio mostra un pezzo di audio come forma d'onda o come spettrogramma. Le sue funzioni seguono l'Edison di FL Studio. Selezioni una parte, la modifichi e invii il risultato alla [Playlist](/wiki/playlist/) o a un canale Sampler. Le modifiche restano nell'editor finché non le invii o le salvi.

## Aprirlo

| Dove | Cosa si apre |
|---|---|
| `Vista › Editor audio` | Il sample del canale Sampler selezionato, oppure un editor vuoto se nessun canale sample è selezionato. Non ha un tasto predefinito; assegnane uno nel gestore delle [Scorciatoie](/wiki/shortcuts/) (`Apri l'editor audio`) |
| `Modifica › Editor audio...` | Un editor vuoto, in cui registrare o aprire un file |
| Channel Rack, clic destro sul nome di un canale Sampler › `Modifica il sample nell'editor audio...` | Il sample di quel canale |
| Pagina del Sampler, clic destro sulla forma d'onda › `Modifica nell'editor audio` | Il sample di quel canale. Vedi [Impostazioni del canale](/wiki/channel-settings/) |
| Playlist, menu di una clip audio › `Modifica campione` | Il sample della clip |
| Browser, menu di un sample › `Modifica nell'editor audio...` | Quel file |
| Mixer, menu di un insert › `Editor audio (registra questo insert)...` | Un editor impostato per registrare quell'insert |
| Menu del pulsante di registrazione › `Registra nell'editor audio...` | Un editor vuoto |

Nel layout a lancio di clip, il pulsante `Modifica` nella vista clip di una clip audio apre il sample nella finestra dell'editor.

## Selezionare

1. Trascina sulla forma d'onda per selezionare una parte.
2. `Shift`+clic sposta sul punto del clic il bordo più vicino della selezione.
3. `Ctrl`+clic posiziona il cursore senza creare una selezione.
4. Un doppio clic seleziona la regione sotto il mouse. Se lì non c'è una regione, seleziona il tratto tra i marker che la circondano, oppure tutto.
5. `Ctrl+A` seleziona tutto. `Esc` rimuove la selezione.

Gli strumenti agiscono sulla selezione, oppure su tutto l'audio quando non c'è una selezione. `Taglia`, `Delete`, `Rifila` e `Silenzio` richiedono una selezione.

La rotella ingrandisce attorno al mouse e `Shift`+rotella scorre. `Vista › La rotella scorre (LYNX)` inverte le due azioni: la rotella scorre e `Ctrl`+rotella ingrandisce.

## Il menu Edit

Il pulsante del menu dell'editor ha `File`, `Formato`, `Modifica`, `Seleziona`, `Strumenti`, `Regioni`, `Vista`, `Snap` e `Registra`. Fai clic con il tasto destro sulla forma d'onda per la maggior parte delle voci di Edit.

| Voce | Cosa fa |
|---|---|
| `Taglia`, `Copia` | Taglia o copia la selezione |
| `Incolla inserendo` | Inserisce gli appunti al cursore |
| `Incolla sostituendo` | Sostituisce la selezione con gli appunti |
| `Incolla mixando` | Mescola gli appunti nell'audio |
| `Incolla con stretch` | Adatta gli appunti alla lunghezza della selezione |
| `Delete` | Rimuove la selezione |
| `Cancella (silenzio)` | Rende silenziosa la selezione |
| `Rifila (mantieni la selezione)` | Mantiene solo la selezione (`Ctrl+Del`, come in Edison) |
| `Inserisci silenzio...` | Aggiunge silenzio al cursore (`Ins`, come in Edison) |
| `Modifica senza clic (morbida)` | Taglia, elimina, ritaglia, incolla e silenzia senza click ai bordi |

Il menu ha anche `Incolla mix (inviluppo)`, `Incolla mix (spettrale)...`, `Incolla sostituendo (drum)`, `Invia la selezione a un nuovo canale Sampler` e `Elimina la parte dopo il loop`.

## Strumenti e barra degli strumenti

Il menu `Strumenti` è raggruppato in `Inviluppo`, `Ampiezza`, `Forma d'onda`, `Tempo`, `Canali`, `Sintesi`, `Script`, `Noise gate`, `Spettrale`, `Regioni` e `Analisi`. Contiene, tra gli altri, `Ampiezza...`, `Normalizza`, `Fade in`, `Fade out`, `Curva del fade`, `Reverse`, `Time stretch / pitch shift...`, `Ricampiona...`, `Pulisci (denoise)...`, `Equalizza...`, `Riverbero a convoluzione...` e `Converti in MIDI`.

La barra degli strumenti ha pulsanti per le modifiche più comuni: `Taglia`, `Copia`, `Incolla`, `Delete`, `Rifila`, `Silenzio`, `Fade in`, `Fade out`, la curva di fade, `Normalizza`, `Ampiezza...`, `Reverse`, `Inverti`, `Centro`, `Stretch...`, `Ricampiona...`, `Marker`, `Regione` e `Imposta loop`.

Uno strumento con impostazioni apre una propria finestra con `Ripristina`, `Anteprima`, `Accetta` e `Annulla`. `Accetta` crea un solo passo di annullamento.

## Annullare

L'editor ha un proprio elenco di annullamento, separato da quello del progetto. `Ctrl+Z` annulla e `Ctrl+Y` ripristina i passi dell'editor. Il pulsante `Cronologia annullamenti` li elenca.

Quando chiudi un editor con modifiche non inviate, ti chiede prima cosa fare: `Invia al canale` (o `Salva con nome...`), `Scarta` o `Annulla`.

## Inviare il risultato

Il pulsante `Invia` contiene:

| Voce | Cosa fa |
|---|---|
| `Invia alla Playlist come clip audio` | Mette l'audio nella Playlist |
| `Invia al canale selezionato` | Dà l'audio al canale Sampler selezionato |
| `Invia a un nuovo canale Sampler` | Crea un nuovo canale con l'audio |
| `Invia la selezione a un nuovo canale Sampler` | Lo stesso, solo con la selezione |
| `Replace the sample of "..."` | Restituisce l'audio al canale da cui proviene |

`File › Salva come WAV` lo salva come file a 16 bit, 24 bit o 32 bit float. Il pulsante di trascinamento trascina la selezione, o l'audio intero, nella Playlist o nel Channel Rack.

## Rilasciare un file

Trascina un file audio dal [Browser](/wiki/browser/) o dal tuo sistema sull'editor. Mentre lo tieni sopra la forma d'onda, questa viene evidenziata con un contorno e indica cosa farà il rilascio.

- Un editor vuoto apre il file.
- Sopra dell'audio, il file lo sostituisce. È un solo passo di annullamento, quindi `Ctrl+Z` riporta l'audio precedente.
- Tieni premuto `Ctrl` mentre rilasci per inserire invece il file al cursore.

## Tasti

Funzionano mentre l'editor ha il focus.

| Tasto | Cosa fa |
|---|---|
| `Space` | Riproduce o ferma |
| `R` | Registra |
| `Del` | Elimina la selezione |
| `Ctrl+Del` | Trim: mantiene solo la selezione |
| `Ins` | Inserisce silenzio al cursore |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Taglia, copia, incolla |
| `Ctrl+Z` / `Ctrl+Y` | Annulla, ripristina |
| `Ctrl+S` | Salva come WAV |
| `Home` / `End` | Cursore all'inizio o alla fine |
| `M` | Aggiunge un marker al cursore |
| `L` | Riproduce in loop |
| `S` | Forma d'onda o spettrogramma |
| `E` | Cosa modifica il mouse: la forma d'onda o un inviluppo |
| `C` | Modifica senza click attiva o disattiva |
| `F` | Zoom indietro completo |
| `+` / `-` | Ingrandisce o riduce |
| `1` to `5` | Modalità di snap |
| `F2` | Proprietà del sample |

## Vedi anche

- [Registrazione](/wiki/recording/)
- [Impostazioni del canale](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Cronologia di annullamento](/wiki/undo-history/)
