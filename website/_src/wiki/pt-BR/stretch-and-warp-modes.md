---
source: 548099bc59
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Para tocar um sample em outro andamento sem mudar o tom, o LYNX SHARE o estica. Há várias maneiras de fazer isso e cada uma serve a um tipo de som. O resultado é renderizado em segundo plano e guardado em um cache, então a primeira reprodução depois de uma mudança pode precisar de um instante.

## Onde escolher o modo

| Onde | Quais modos lista |
|---|---|
| A janela de configurações do canal, seção `Esticamento de tempo`, a caixa `Modo` | `Reamostrar`, `Geral`, `Bateria / transientes`, `Voz / mono`, `Beats`, `Tons`, `Textura`, `Complexo` |
| A vista de clipe de um clipe de áudio no [layout Clip-launch](/wiki/layouts/), a caixa de modo de warp | `Beats`, `Tons`, `Textura`, `Re-Pitch`, `Complexo`, `Complex Pro`, e abaixo de uma linha `Geral`, `Bateria / transientes`, `Voz / mono` |
| `Ferramentas › Macros › Mudar todos os canais de clipe de áudio para` e `Mudar os canais de clipe de áudio selecionados para` | `Reamostrar`, `Geral`, `Bateria / transientes`, `Voz / mono`, `Beats`, `Tons`, `Textura`, `Complexo` para todos os clipes de áudio ou para os selecionados |

No layout Clip-launch, o botão `Distorção` liga ou desliga o acompanhamento do andamento. Desligado, o sample toca na própria velocidade. Uma mudança de modo ali afeta só aquele clipe: se outros clipes tocam o mesmo áudio, ele ganha uma cópia própria.

## Os modos

| Modo | Melhor para | Notas |
|---|---|---|
| `Reamostrar` (`Re-Pitch` na vista de clipe) | Sons em que uma mudança de tom não incomoda, como uma desaceleração estilo fita, risers ou efeitos sonoros | Velocidade e tom mudam juntos. Sem artefatos de esticamento e o mais leve para a CPU |
| `Geral` | Mixagens completas, acordes, pads, qualquer coisa com muitos sons ao mesmo tempo | O modo versátil do FL. Músicas importadas do FL com um sample de tom mantido normalmente tocam nele |
| `Bateria / transientes` | Loops de bateria e sons percussivos, plucks | Mantém os ataques nítidos. Use-o em vez de `Geral` quando acelerar muito um loop de bateria |
| `Voz / mono` | Uma voz ou um instrumento, como uma linha cantada ou um baixo | Suave para sons isolados. Não serve para mixagens completas |
| `Beats` | Loops rítmicos com batidas claras | Corta o áudio em pedaços e move os pedaços. Opções: `Preservar` (onde cortar: nos transientes ou numa grade de 1 compasso a 1/32), `Loop Off / Loop Forward / Loop Back-and-Forth` para o que preenche o vão ao desacelerar, e `Envelope dos transientes` (um fade em cada pedaço) |
| `Tons` | Linhas melódicas isoladas, baixo, instrumentos solo | Ajustado a som com altura definida. Opção: `Tamanho do grão` |
| `Textura` | Pads, ambiências, sons ruidosos ou complexos, efeitos criativos | Um esticamento granular. Opções: `Tamanho do grão` e `Flux` (quanto o tempo dos grãos varia ao acaso) |
| `Complexo` | Músicas inteiras e material misturado | O modo geral para mixagens completas. Pode suavizar as batidas da bateria em esticamentos grandes |
| `Complex Pro` | Músicas inteiras quando você também as transpõe | Acrescenta `Formantes` (quanto do caráter da voz se mantém ao transpor) e `Envelope`. Só na vista de clipe |

## Dicas

- Comece pelo modo que combina com o som. Se o resultado ficar borrado, tente o seguinte da tabela.
- Uma pequena mudança de andamento (cerca de 10 por cento para qualquer lado) funciona em quase todos os modos. Esticamentos grandes mostram as diferenças.
- Para um loop de bateria acelerado ao dobro da velocidade, `Bateria / transientes` ou `Beats` se saem melhor que `Geral`.
- `Re-Pitch` não tem transposição própria, porque o tom dele segue a velocidade.
- `Textura` e `Complex Pro` têm uma opção `Clássico` e uma `Medido`, para o comportamento antigo e o novo. Um projeto salvo antes da 0.1.30 mantém `Clássico`. Trabalhos novos usam `Medido`.

## Quando o tempo sai pela metade ou em dobro

Um detector de tempo pode ouvir um loop na metade ou no dobro da velocidade real: um beat de 140 BPM lido como 70 BPM, ou um groove de 85 BPM lido como 170 BPM. O clipe então segue o projeto na velocidade errada, e as batidas caem a cada duas linhas da grade ou entre elas.

- Em `Analisar sample` (`Ferramentas › Analisar sample...`), `÷2` e `×2` ao lado do tempo dividem ou dobram a leitura antes de você usá-la.
- `Detectar andamento` pergunta a faixa de tempo em que o sample mais provavelmente está. Escolha a faixa que contém o tempo real, ou digite o tempo.
- `Auto-warp` usa primeiro um tempo escrito no nome do arquivo, como `loop 140 bpm`. Sem ele, um loop de até um minuto é lido como 1, 2, 4, 8 ou mais tempos, a contagem que fica mais perto do tempo do projeto. Por isso, ajuste o tempo do projeto perto do tempo do loop, ou coloque o tempo no nome do arquivo, antes de rodá-lo. Se os marcadores ainda caírem a cada dois tempos, desfaça com `Ctrl+Z`, corrija o tempo e rode de novo.

## Modos do FL Studio e projetos

O FL Studio lista mais modos de esticamento do que o LYNX SHARE. Em um projeto do FL Studio, um clipe de áudio mantém o nome do modo e volta ao `.flp` sem mudanças, mas toca com o mais próximo dos modos do LYNX SHARE: os gerais como `Geral`, os de bateria ou transientes como `Bateria / transientes`, os mono ou de fala como `Voz / mono`. Os modos de fatia tocam como `Bateria / transientes`. O som não será idêntico ao do próprio FL Studio, porque o motor é diferente.

Os sets do Live mantêm o modo de warp e os warp markers de cada clipe na importação e na exportação de `.als`; veja [Vindo do Ableton Live](/wiki/coming-from-ableton/) e [Importar projetos](/wiki/importing-projects/).

## Veja também

- [Playlist](/wiki/playlist/)
- [Channel Rack](/wiki/channel-rack/)
- [Vindo do Ableton Live](/wiki/coming-from-ableton/)
