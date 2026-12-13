---
source: 5fd4d910c0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Due strumenti portano il suono di LYNX SHARE verso l'hardware vero. `Destinazione dell'uscita audio` manda un insert alle uscite della tua interfaccia audio. `Hardware Insert` è un effetto che manda il suono fuori, lo riprende in ingresso e lo allinea con il resto del mix.

Entrambi richiedono un dispositivo audio con più di un'uscita o di un ingresso. Sceglilo prima in [Configurazione audio](/wiki/audio-setup/).

## Mandare un insert a un'uscita

1. Apri il [Mixer](/wiki/mixer/) e seleziona un insert.
2. Nel pannello degli effetti, clicca il riquadro di uscita in basso. Il suo menu ha il titolo `Destinazione dell'uscita audio`.
3. Apri `Invia a un'uscita hardware (opzionale)`. Sul Master si chiama `Uscita hardware`.
4. Scegli una `Coppia stereo`, oppure una singola uscita sotto `Mono (un'uscita)`.

L'insert suona comunque attraverso il Master. L'uscita hardware è una copia extra del suo segnale dopo il fader. È ritardata in modo da restare a tempo con il Master.

Per una singola uscita, ogni canale ha un piccolo menu:

| Scelta | Cosa esce |
|---|---|
| `Somma di L + R (mono)` | Sinistra e destra mixate. Un suono centrato mantiene il suo livello |
| `Solo lato sinistro` | Il lato sinistro |
| `Solo lato destro` | Il lato destro |

`Torna al solo Master` rimuove l'uscita extra. Sul Master, `Torna all'uscita predefinita` torna alla prima coppia, e `(nessuno)` spegne l'uscita propria del Master. Una scelta che il dispositivo non ha viene mostrata come `(mancante)`. La nota sotto la lista te lo ricorda quando il tuo dispositivo ha solo 2 uscite.

Usalo per mix in cuffia, controller di monitor e setup dal vivo. `File › Esporta` può anche scriverle tutte in un solo file: nella finestra di esportazione imposta `Canali` su `Uscite hardware, un canale ciascuna (LYNX)`.

## Far passare una traccia da un'unità esterna

`Hardware Insert` è un extra di LYNX SHARE. Aggiungilo a uno slot effetto come qualsiasi effetto.

| Controllo | Cosa fa |
|---|---|
| `Invia`, `Return` | Livello in uscita e livello di ritorno, 24 dB in entrambi i sensi |
| `Dry/wet` | `Dry/wet` al valore predefinito invia solo il ritorno. Abbassalo per mescolare l'originale |
| `Inverti` | Inverte la fase del ritorno |
| `Uscita`, `Output mono` | L'uscita del dispositivo a cui è collegata la tua unità, come coppia o mono |
| `Ingresso`, `Input stereo` | L'ingresso del dispositivo su cui torna il ritorno, come coppia o un canale |
| `Ping` | Misura l'andata e ritorno |

Fallo una volta per ogni setup:

1. Collega con i cavi l'uscita alla tua unità e l'unità a un ingresso.
2. Scegli `Uscita` e `Ingresso`. Finché non lo fai, l'editor dice `Scegli l'uscita e l'ingresso a cui è collegata la tua apparecchiatura`.
3. Clicca `Ping`. LYNX SHARE manda fuori alcuni click e li ascolta sul ritorno. La finestra mostra l'andata e ritorno in campioni e in millisecondi, poi `Misurato: ritardo compensato`.

L'andata e ritorno viene comunicata come ritardo del plugin, così le altre tracce vengono ritardate della stessa quantità e tutto resta a tempo. Se un ping fallisce, la finestra dice perché: nessun click è tornato (controlla il cavo e il livello di ritorno), mancavano dei click, oppure l'andata e ritorno non era stabile.

Se cambi il dispositivo audio o la dimensione del buffer, il tempo misurato non è più valido. LYNX SHARE chiede `Esegui il ping ora` o `Più tardi` quando se ne accorge, e l'insert dice `Misurato per un'altra configurazione audio`.

## Esportazioni

L'hardware non può andare più veloce del brano, quindi una normale esportazione fa passare il segnale secco attraverso un Hardware Insert, comunque ritardato per restare allineato. Per tenere il ritorno nel file, spunta `Renderizza attraverso l'hardware in tempo reale` nella finestra di esportazione. L'esportazione dura allora quanto il brano e il trasporto va lasciato in pace. Vedi [Esportazione](/wiki/exporting/).

## Correlati

- [Mixer](/wiki/mixer/)
- [Configurazione audio](/wiki/audio-setup/)
- [Registrazione](/wiki/recording/)
