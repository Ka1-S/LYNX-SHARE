---
source: b00f9c203e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Il Mixer

![Il Mixer con una strip per traccia](/assets/img/learn/mixing-basics-1.webp)

1. Apri il Mixer con `F9`. Ogni traccia ha una strip: nome, pan, fader, mute, solo e meter.
2. La strip Master, a sinistra, è ciò che senti e ciò che scrive un'esportazione.

## Livello e pan

![Un fader abbassato](/assets/img/learn/mixing-basics-2.webp)

1. Trascina un fader per impostare il livello della traccia. Imposta prima i livelli, prima di qualsiasi effetto.
2. La manopola sopra il fader porta la traccia a sinistra o a destra.

Quando fai il pan di un suono, cambia un po' anche il suo livello. In LYNX SHARE, come in FL Studio, una traccia con il pan al centro suona al suo livello normale (0 dB). Più giri la manopola, più il lato verso cui giri diventa forte, fino a 3 dB in più proprio al limite, mentre l'altro lato sfuma fino al silenzio. Quindi un suono con il pan tutto a sinistra o a destra è un po' più forte dello stesso suono al centro. Tienilo presente quando imposti i livelli, e ricontrolla il bilanciamento dopo aver portato qualcosa molto ai lati.

Questa è la legge di panoramica `Circolare` di FL Studio. I progetti possono usare invece la legge `Triangolare`, in cui il lato più forte non riceve mai un aumento. La scelta è in `Opzioni › Impostazioni del progetto (tempo, indicazione di tempo)...`, sotto `Legge di panoramica`. Un progetto di FL Studio porta con sé la propria impostazione.

## Mute, solo e il meter

![Solo su una traccia](/assets/img/learn/mixing-basics-3.webp)

1. L'interruttore verde mette in mute una traccia; cliccalo di nuovo per riattivarla.
2. `S` mette la traccia in solo: senti solo lei. Cliccalo di nuovo per sentire tutto.
3. Guarda il meter del Master: tieni i picchi più alti fuori dal rosso.

## Headroom

1. Dentro LYNX SHARE una traccia o il Master possono superare 0 dB senza danni: il mix viene calcolato con molto più spazio di quanto ne abbia un file.
2. Ciò che esce da LYNX SHARE ha un tetto. La scheda audio e le esportazioni a 16 o 24 bit, MP3, OGG e M4A tagliano al fondo scala ogni campione che lo supera. Sul Master non c'è un soft clipper, quindi gli sforamenti forti suonano aspri. Un WAV a 32 bit float li conserva.
3. Lascia qualche dB di headroom: abbassa i fader invece di alzare il Master, oppure metti un limiter per ultimo sul Master.

Vedi anche [Mixer](/wiki/mixer/).
