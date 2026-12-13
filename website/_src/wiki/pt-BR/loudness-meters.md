---
source: e5e47ce72e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Um medidor de fader mostra o quanto um som está alto em um instante. Para julgar uma música inteira, você também precisa saber o quanto ela soa alta ao longo do tempo. O LYNX SHARE tem os dois: os medidores de pico do Mixer e um medidor de loudness que segue o padrão usado por emissoras e serviços de streaming (ITU-R BS.1770-4, como na EBU R 128).

## Os termos

| Nome | O que significa |
|---|---|
| Pico | O nível mais alto de um único sample. Os medidores do Mixer o mostram, com uma breve retenção e uma luz vermelha de clip |
| True peak (dBTP) | O nível mais alto que o som atinge entre os samples, encontrado com sobreamostragem de 4 vezes. Pode ser mais alto que o pico de sample, e é nele que um conversor ou um codificador de MP3 pode clipar |
| LUFS | Unidades de loudness, relativas ao fundo de escala. O som é ponderado como o ouvido o percebe, então os graves contam menos. Mais alto (mais perto de 0) é mais forte |
| Momentary | Loudness dos últimos 0,4 segundo |
| Short-term (`S`) | Loudness dos últimos 3 segundos |
| Integrated (`I`) | Loudness da música inteira desde o último reset. O silêncio e as partes muito baixas ficam de fora |
| LRA | Faixa de loudness: quanto a loudness varia ao longo da música, em LU. Um master pop plano tem uma faixa pequena, uma mixagem de cinema, uma grande |
| Correlação | O quanto os lados esquerdo e direito concordam: +1 é mono, 0 é largo, abaixo de 0 significa fora de fase e uma reprodução em mono perde som |

## Medir o Master

1. Abra `Opções › Mixer` e ligue `Medidor de loudness ao lado do Master (LYNX)`. Ele também está no menu do Mixer.
2. Toque a música inteira, com o Master fora do vermelho.
3. Leia `S`, `I` e `TP` no painel ao lado da faixa do Master. `S` é a loudness de curto prazo, `I` a loudness integrada desde o último reset e `TP` o true peak. Clique em `Restaurar` para recomeçar.

O painel desenha barras com uma linha atravessando a barra para a loudness integrada. Um valor não mostra nada até que som suficiente tenha sido medido, pelo menos 3 segundos para o valor de curto prazo. O medidor vem desligado e não gasta CPU quando está desligado.

O menu `Exibir` do Mixer também tem `Valores de pico sob os medidores (LYNX)`, que imprime o pico mais alto sob cada faixa, e `Barras de correlação (LYNX)`. `Alt+click` em um medidor limpa de uma vez todas as luzes de clip e retenções de pico.

## O medidor completo no Apex Limiter

Clique em `LUFS` no Apex Limiter para ver a loudness momentary, short-term e integrada, a faixa de loudness e o pico. Uma caixa `Alvo de loudness` desenha uma linha nas barras. As opções dela são `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS` e `-9 LUFS`. Uma chave escolhe entre pico de sample e true peak, e `Restaurar` recomeça a medição. Veja [Plugins](/wiki/plugins/).

## O que buscar

| Onde toca | Uma meta comum |
|---|---|
| Serviços de streaming | Cerca de -14 LUFS integrados. Muitos deles baixam as músicas mais altas até perto desse nível |
| Rádio e TV na Europa | -23 LUFS integrados (EBU R 128) |
| Masters para clube ou download, bem altos | -11 a -9 LUFS, o que deixa pouca faixa dinâmica |
| Qualquer um deles | True peak abaixo de -1 dBTP, para que o arquivo convertido não clipe |

As metas são guias, não leis. Os serviços diferem entre si e as mudam. Confira a do serviço para o qual você entrega. Um número menor não é uma música pior: se você mira alto demais, perde o punch, e o serviço a abaixa de qualquer jeito.

Para chegar a uma meta, mixe com o medidor funcionando e depois use um limiter ou `Arquivo › Exportar › Masterizar...` (`Ctrl+Alt+M`). A exportação Master oferece `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS` e `-23 LUFS`. Ela mantém os picos abaixo de -1 dB de true peak e diz o que fez, por exemplo `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## Veja também

- [Mixer](/wiki/mixer/)
- [Exportação](/wiki/exporting/)
- [Noções básicas de mixagem](/learn/mixing-basics/)
