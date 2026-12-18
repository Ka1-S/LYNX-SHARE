---
source: cf4365cd92
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Dois extras do LYNX SHARE tornam o app jogável sem mouse e teclado. Os dois vêm desligados até você ligá-los, e podem ser ignorados sem custo algum.

## Tela de toque

O modo Touch foi feito para notebooks e tablets com tela de toque. O mouse continua funcionando como antes.

1. Quando o LYNX SHARE vê um dedo pela primeira vez, ele oferece `Ligar o Modo toque`. Você também pode usar `Exibir › Modo toque` no layout Simple, ou a chave em `Opções › Extras do LYNX...`.
2. Use os dedos.

| Gesto | O que faz |
|---|---|
| Toque | Um clique |
| Arrastar | Um arraste de mouse. O dedo pode se mover até uns 10 pixels e ainda contar como um toque |
| Toque longo (cerca de meio segundo) | Um clique direito naquele lugar: o menu do que está sob o seu dedo. Funciona em todos os layouts |
| Toque longo em um knob | Abre um pop-up de valor com botões `-` e `+` |
| Dois dedos se movendo juntos | Rola a linha do tempo e o editor |
| Pinça | Dá zoom na linha do tempo e no editor |

No [layout Simple](/wiki/simple-layout/), o modo Touch também deixa os controles do tamanho de um dedo (o mesmo que `Controles grandes (tamanho para toque)` no menu `Exibir`). A rolagem com dois dedos e a pinça funcionam só no layout Simple. Nos outros layouts você tem toque, arraste e toque longo.

Para tocar notas com o dedo, veja o teclado de toque em [Controladores MIDI](/wiki/midi-controllers/).

## Controle de videogame

Um controle de videogame comanda o transporte e pode ser vinculado a qualquer controle. Funciona no Windows e no Linux com controles estilo Xbox. No macOS, marcar a opção mostra `Controles de videogame ainda não são compatíveis com este sistema. Use um controlador MIDI em vez disso.`

1. Ligue o controle.
2. Abra `Opções › Configurações de MIDI...` (`F10`) e marque `Usar um controle de videogame`.
3. O LYNX SHARE mostra `Controle de videogame conectado`. Ele mostra `Controle de videogame desconectado` quando você o desliga.

### O mapa padrão

| Controle | O que faz |
|---|---|
| `A` | Tocar / parar |
| `B` | Gravar |
| `X` | Desfazer |
| `Y` | Metrônomo |
| D-pad para cima / para baixo | Faixa anterior / próxima faixa |
| D-pad para a esquerda / para a direita | Um compasso para trás / um compasso para a frente |
| `LB` / `RB` | Pattern anterior / próximo pattern |
| `Início` | A janela de exportação |
| `Voltar` (segurar) | Mostra uma imagem de todo o mapa |
| `LT` / `RT` | O volume da faixa selecionada diminui / aumenta enquanto segurados, 12 dB por segundo com o gatilho a fundo |
| Analógico esquerdo, para a esquerda e para a direita | O pan da faixa selecionada |
| Analógico direito | Livre: vincule-o a qualquer knob |

### Vincular um botão ou analógico a um controle

Todo botão e analógico também envia um controlador MIDI no canal 16. Os botões enviam 127 quando apertados e 0 quando soltos. Os analógicos e gatilhos enviam de 0 a 127, com os analógicos centrados em 64.

1. Clique com o botão direito em um knob e escolha `Vínculo rápido: mova um knob no controlador (LYNX)`.
2. Mova o analógico ou aperte o botão no controle.

O vínculo funciona como qualquer outro [vínculo de controlador MIDI](/wiki/midi-controllers/). Os controladores usados são 102 a 115 para os 14 botões, 20 e 21 para os gatilhos e 116 a 119 para os eixos dos analógicos.

## Veja também

- [Layout Simple](/wiki/simple-layout/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Configurações](/wiki/settings/)
