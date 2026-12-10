---
source: e5e47ce72e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Een fadermeter toont hoe luid een geluid op één moment is. Om een hele song te beoordelen moet je ook weten hoe luid hij over de tijd aanvoelt. LYNX SHARE heeft beide: de piekmeters van de Mixer en een loudnessmeter die de norm volgt die omroepen en streamingdiensten gebruiken (ITU-R BS.1770-4, zoals in EBU R 128).

## De begrippen

| Naam | Wat het betekent |
|---|---|
| Peak | Het hoogste niveau van één sample. De Mixer-meters tonen het, met een korte hold en een rood clip-lampje |
| True peak (dBTP) | Het hoogste niveau dat het geluid tussen de samples bereikt, gevonden met 4 keer oversampling. Het kan hoger zijn dan de samplepiek, en het is waarop een converter of een MP3-encoder kan clippen |
| LUFS | Loudness-eenheden, relatief aan full scale. Het geluid wordt gewogen zoals het oor het hoort, dus bas telt minder mee. Hoger (dichter bij 0) is luider |
| Momentary | Loudness over de laatste 0,4 seconden |
| Short-term (`S`) | Loudness over de laatste 3 seconden |
| Integrated (`I`) | Loudness van de hele song sinds de laatste reset. Stilte en zeer zachte delen blijven buiten beschouwing |
| LRA | Loudness range: hoeveel de loudness over de song beweegt, in LU. Een vlakke pop-master heeft een klein bereik, een filmmix een groot |
| Correlation | Hoeveel de linker- en rechterkant het eens zijn: +1 is mono, 0 is breed, onder 0 betekent uit fase en bij monoweergave verlies je geluid |

## De Master meten

1. Open `Opties › Mixer` en zet `Luidheidsmeter naast de Master (LYNX)` aan. Het staat ook in het menu van de Mixer.
2. Speel de hele song af, met de Master uit het rood.
3. Lees `S`, `I` en `TP` af in het paneel naast de Master-strip. `S` is de loudness op korte termijn, `I` de geïntegreerde loudness sinds de laatste reset en `TP` de true peak. Klik op `Reset` om opnieuw te beginnen.

Het paneel tekent balken met een lijn dwars over de balk voor de geïntegreerde loudness. Een waarde toont niets totdat er genoeg geluid is gemeten, minstens 3 seconden voor de waarde op korte termijn. De meter staat standaard uit en kost geen CPU als hij uit staat.

Het menu `Beeld` van de Mixer heeft ook `Piekwaarden onder de meters (LYNX)`, dat de hoogste piek onder elke strip afdrukt, en `Correlatiebalken (LYNX)`. `Alt+click` op een meter wist alle clip-lampjes en peak holds in één keer.

## De volledige meter in Apex Limiter

Klik op `LUFS` in Apex Limiter om momentary, short-term en integrated loudness, het loudnessbereik en de piek te zien. Een vak `Luidheidsdoel` tekent een lijn op de balken. De keuzes zijn `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS` en `-9 LUFS`. Een schakelaar kiest tussen samplepiek en true peak, en `Reset` start de meting opnieuw. Zie [Plugins](/wiki/plugins/).

## Waar je op mikt

| Waar het speelt | Een gangbaar doel |
|---|---|
| Streamingdiensten | Rond -14 LUFS integrated. Veel diensten zetten luidere songs naar dit niveau omlaag |
| Omroep, tv en radio in Europa | -23 LUFS integrated (EBU R 128) |
| Luide club- of downloadmasters | -11 tot -9 LUFS, wat weinig dynamisch bereik overlaat |
| Alle | True peak onder -1 dBTP, zodat het geconverteerde bestand niet clipt |

Doelen zijn richtlijnen, geen wetten. Diensten verschillen en veranderen ze. Controleer die waarvoor je levert. Een lager getal is geen slechtere song: als je te luid mikt, verlies je de punch, en de dienst draait hem toch omlaag.

Om een doel te halen mix je met de meter aan, en gebruik je daarna een limiter of `Bestand › Exporteren › Masteren...` (`Ctrl+Alt+M`). De Master-export biedt `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS` en `-23 LUFS`. Hij houdt de pieken onder -1 dB true peak en vertelt wat hij deed, bijvoorbeeld `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## Gerelateerd

- [Mixer](/wiki/mixer/)
- [Exporteren](/wiki/exporting/)
- [Mixen voor beginners](/learn/mixing-basics/)
