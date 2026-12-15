---
source: b00f9c203e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## O Mixer

![O Mixer com uma faixa para cada trilha](/assets/img/learn/mixing-basics-1.webp)

1. Abra o Mixer com `F9`. Cada trilha tem uma faixa: nome, pan, fader, mute, solo e medidor.
2. A faixa Master, à esquerda, é o que você ouve e o que uma exportação grava.

## Nível e pan

![Um fader abaixado](/assets/img/learn/mixing-basics-2.webp)

1. Arraste um fader para ajustar o nível da trilha. Ajuste os níveis primeiro, antes de qualquer efeito.
2. O botão acima do fader leva a trilha para a esquerda ou para a direita.

Quando você faz o pan de um som, o nível dele muda um pouco também. No LYNX SHARE, como no FL Studio, uma trilha com pan no centro toca no nível normal (0 dB). Quanto mais você gira o botão, mais alto fica o lado para onde gira, até 3 dB mais alto na ponta, enquanto o outro lado some até o silêncio. Então um som com pan total à esquerda ou à direita fica um pouco mais alto que o mesmo som no centro. Tenha isso em mente ao ajustar os níveis, e confira o equilíbrio de novo depois de levar algo bem para a ponta.

Esta é a lei de pan `Circular` do FL Studio. Os projetos podem usar a lei `Triangular`, em que o lado mais alto nunca ganha reforço. A escolha fica em `Opções › Configurações do projeto (andamento, fórmula de compasso)...`, em `Lei de panorâmica`. Um projeto do FL Studio traz a própria configuração junto.

## Mute, solo e o medidor

![Solo numa trilha](/assets/img/learn/mixing-basics-3.webp)

1. A luz verde silencia a trilha; clique de novo para trazer de volta.
2. `S` deixa a faixa em solo: você ouve só ela. Clique de novo para ouvir tudo.
3. Olhe o medidor do Master: deixe os picos mais altos fora do vermelho.

## Headroom

1. Dentro do LYNX SHARE, uma faixa ou o Master pode passar de 0 dB sem estrago: a mixagem é calculada com muito mais espaço do que um arquivo tem.
2. O que sai do LYNX SHARE tem um teto. A placa de som e as exportações em 16 ou 24 bits, MP3, OGG e M4A cortam no fundo de escala toda amostra acima dele. Não há soft clipper no Master, então os excessos altos soam ásperos. Um WAV de 32 bits float os mantém.
3. Deixe alguns dB de headroom: abaixe os faders em vez de subir o Master, ou ponha um limiter no fim do Master.

Veja também [Mixer](/wiki/mixer/).
