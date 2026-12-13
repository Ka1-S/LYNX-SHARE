---
source: 034d49993c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Il meter `CPU` nella barra degli strumenti mostra quanto di un core del processore usa l'audio. 100 % significa che un core è occupato per tutto il tempo che dura l'audio. Quando si avvicina al massimo, il suono scricchiola. I passi qui sotto vanno dal più rapido al più impegnativo.

## 1. Trova cosa pesa

1. Apri `Strumenti › Monitor delle prestazioni dei plugin...` (si apre anche con un doppio clic sul meter `CPU`).
2. Riproduci il brano. Ogni plugin o effetto integrato è una riga, con `Ora`, `Media`, `Picco`, `Più lunga` e `Picchi`.
3. Clicca una colonna per ordinare. `Solo plugin` nasconde gli strumenti e gli effetti propri di LYNX SHARE. `Blocca` ferma i numeri così puoi leggerli, e `Azzera alla riproduzione` fa ripartire le medie ogni volta che premi play.
4. Guarda `Più lunga` e `Picchi`. Un plugin la cui singola chiamata impiega quasi metà del tempo del buffer è quello che fa singhiozzare il suono, anche se la sua media è bassa.

Quando il suono salta, il suggerimento nomina anche il canale o l'effetto più lento in quel blocco. Vedi [Risoluzione dei problemi](/wiki/troubleshooting/).

## 2. Smart disable

Un effetto o uno strumento con Smart disable non viene chiamato quando non ha nulla da suonare, quindi in silenzio costa quasi nulla. È attivo per impostazione predefinita.

- In `Opzioni › Impostazioni audio...`, la sezione `CPU` ha `Smart disable`. Se lo disattivi, ogni effetto viene elaborato sempre, qualunque sia il suo interruttore.
- `Smart disable per i nuovi plugin strumento` dà l'interruttore a ogni nuovo canale strumento. Un plugin allora non viene chiamato finché non riceve note e il suo suono è silenzioso da 4 secondi.
- Il menu dello slot effetto e il menu della finestra del plugin hanno `Smart disable` per un singolo plugin.
- `Strumenti › Macro › Attiva/disattiva smart disable per tutti i plugin` lo attiva per tutti insieme. LYNX SHARE mostra un suggerimento con questa voce quando è spento su molti effetti.

Un plugin con una coda lunga, come un riverbero, continua a suonare finché la coda non è silenziosa. Un plugin che produce suono da solo (uno strumento senza note, un generatore di rumore) non dovrebbe averlo attivo.

## 3. Effetti pesanti

La maggior parte degli effetti di LYNX SHARE costa poco. Alcuni sono molto più pesanti degli altri, soprattutto quelli che modellano molto o lavorano su tutto lo spettro: per esempio `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism` e i riverberi lunghi. Anche diversi strumenti, come `Kepler`, `Morphine` e `Ogun`, sono pesanti.

- Usane uno su un bus invece che su ogni canale.
- Abbassa la qualità o l'oversampling di un effetto pesante mentre scrivi, e alzali per l'export.
- `Qualità di ricampionamento` in `Opzioni › Impostazioni audio...` costa di più a 64 punti e oltre. Un export usa sempre sinc a 32 punti.
- Congela un canale pesante: clicca col destro sul canale nel Channel rack e scegli `Blocca`. Vedi [Channel rack](/wiki/channel-rack/).

## 4. Dimensione del buffer

In `Opzioni › Impostazioni audio...`, un `Dimensione del buffer` più grande dà più spazio alla CPU e meno scricchiolii, e uno più piccolo risponde più in fretta quando suoni una tastiera. Alzalo mentre mixi e abbassalo mentre registri. Vedi [Configurare l'audio](/wiki/audio-setup/).

## 5. Render ahead

`Elabora in anticipo (meno CPU con buffer piccoli)` si trova nella sezione `CPU` di `Opzioni › Impostazioni audio...`. È attivo per impostazione predefinita. Le tracce che nessuno suona dal vivo vengono renderizzate un po' in anticipo su un altro thread, così un progetto pesante regge un buffer piccolo. Gli ingressi, i canali che suoni e tutto ciò che alimentano restano in tempo reale. Una modifica a una delle altre tracce può essere sentita con un ritardo fino a circa 25 ms. Se ti dà fastidio, disattivalo.

`Elaborazione multithread dei generatori` e `Elaborazione multithread del mixer` sono nella stessa sezione. Possono migliorare le prestazioni della CPU su un computer con più core.

## Quanto è grande la differenza?

Sul computer dell'autore, i progetti demo di FL Studio Thief ed Exoplanet suonano con LYNX SHARE a circa 0,4 volte la CPU che usano in FL Studio. Un set di Live con riverberi pesanti suona a circa 0,6 volte la sua CPU in Live. Sono misure su un solo computer, non una promessa, e il resto dipende dai tuoi plugin.

## Correlati

- [Configura il tuo audio](/learn/audio-setup/)
- [Risoluzione dei problemi](/wiki/troubleshooting/)
- [Channel rack](/wiki/channel-rack/)
