---
source: fbeb7f84ed
---
![O layout de lançamento de clipes: uma grade de clipes e cenas à esquerda, o Picker e a Playlist à direita](/assets/img/cliplaunch.webp)

Troque pelo botão de layout ao lado dos menus ou por `Exibir › Layout`, a primeira linha do menu Exibir, que mostra o layout em uso (por exemplo, `Layout: Pattern`). Os dois listam `Pattern (FL Studio)`, `Lançamento de clipes (Ableton Live)` e `Simples (BandLab)`. A mesma escolha está em `Opções › Configurações gerais`, em Layout. A escolha é mantida quando você fecha o programa. Na primeira vez que o LYNX SHARE abre, um cartão de boas-vindas pergunta de onde você vem e escolhe o layout certo.

O layout Pattern, o que abre de início, funciona como o FL Studio: o Channel Rack, os patterns, o Piano Roll, a Playlist e o Mixer. O layout de lançamento de clipes, no estilo do Ableton Live, acrescenta uma grade de clipes com cenas ao lado da Playlist, um mixer da sessão e as visões de clipe e de dispositivo; os patterns e o Channel Rack continuam disponíveis. O layout Simple mistura o estilo acessível de janela única do BandLab com o jeito de trabalhar do FL Studio Mobile: faixas e linha do tempo, loops, pads e gravação rápida. Trocar de layout só muda as janelas: o projeto continua o mesmo.

## Disparar clipes na grade

1. Escolha `Exibir › Layout › Lançamento de clipes (Ableton Live)`. A grade de clipes aparece ao lado da Playlist.
2. Clique com o botão direito em um slot vazio, escolha `Colocar um pattern aqui` e selecione um pattern. Dar um clique duplo em um slot vazio coloca ali o pattern atual.
3. Clique no triângulo à esquerda do clipe para disparar. Se o transporte estiver parado, ele começa.
4. Clique no triângulo de uma cena, na coluna `Cenas`, para disparar todos os clipes daquela linha.
5. Clique em `Parar todos os clipes` para pará-los.
6. Clique em `Voltar à Playlist` para deixar as faixas tocarem de novo os clipes da Playlist.

## O que muda na tela

- A grade de clipes aparece ao lado da Playlist. As faixas da Playlist são as colunas e as cenas são as linhas.
- A barra de título da Playlist ganha um seletor `Ambos`, `Grade`, `Song`. `Grade` mostra só a grade, `Song` só a Playlist.
- Na primeira vez, o Channel Rack fica escondido. `F6` ou o botão dele na barra de ferramentas o mostra.
- As faixas de automação da Playlist são ligadas.
- O layout das janelas é guardado por estilo, então cada estilo volta como você o deixou.
- Sob a grade, o botão `Mixer` mostra ou esconde o mixer Session, como no Ableton Live: `Entrada/Saída` (`Áudio de`, `Monitorar`, `Áudio para`), `Envios`, `Atraso da faixa` e o volume de cada faixa com o ativador, o solo, o botão de armar e o medidor, além da faixa `Principal`.
- `Grooves`, sob a grade, mostra o Groove Pool. `Aplicar groove nas notas` grava um groove nas notas de um clipe MIDI.
- Os botões `MIDI` e `Tom` iniciam o MIDI Map Mode e o Key Map Mode. Veja [Controladores MIDI](/wiki/midi-controllers/).

## A grade

Um clipe disparado não começa na hora. Ele espera o próximo ponto de quantização de disparo, e o triângulo dele pisca até lá. A caixa embaixo da grade define a quantização de disparo global, usada por todo clipe configurado como `Global`. Uma parada espera do mesmo jeito.

Clique com o botão direito em um clipe para ver as configurações dele.

| Opção | O que faz |
|---|---|
| `Quantização de disparo` | Quando este clipe começa: `Global`, `Nenhum`, de `8 compassos` até `1/32` |
| `Modo de disparo` | `Gatilho`, `Gate`, `Alternar` ou `Repetições` |
| `Legato (manter a posição)` | O clipe assume a posição de reprodução do clipe que tocava antes naquela faixa |
| `Loop` | Ligado: o clipe se repete. Desligado: toca uma vez e depois a faixa para |
| `Ação seguinte` | O que acontece depois do clipe: duas ações com uma chance cada, e o tempo depois do qual elas agem |
| `Criar cadeia de ações seguintes` | Com vários clipes selecionados: cada um toca uma vez e segue para o próximo, e o último volta ao primeiro, como no Ableton Live |
| `Delete` | Esvazia o slot |

Clique com o botão direito em um slot vazio para ver `Botão de parar (uma cena para esta faixa aqui)`. Clicar no quadrado à esquerda de um slot vazio para aquela faixa. Clique com o botão direito em uma cena para ver `Inserir cena`, `Adicionar cena abaixo`, `Excluir cena`, `Renomear cena...` e o tempo da cena.

Os clipes podem ser recortados, copiados, colados e duplicados (`Ctrl+D`) pelo menu deles, e arrastados entre slots e de ou para a Playlist. Um pattern ou um sample arrastado do Browser, ou arquivos de áudio soltos de fora, preenchem o slot em que caem, e o áudio solto é ajustado ao andamento do projeto. O menu de uma cena também tem `Duplicar` e `Capturar e inserir cena`, que põe os clipes que estão tocando agora em uma cena nova. `Exibir › Andamento e fórmula de compasso das cenas` mostra um andamento e uma fórmula de compasso para cada cena.

O menu do slot também tem duas opções para a grade inteira: `Devolver as faixas à Playlist quando o transporte parar` e `Ações seguintes em toda a grade`.

| Comando | Tecla | O que faz |
|---|---|---|
| Mover | Setas | Seleciona outro slot |
| Disparar clipe | `Enter` | Dispara o clipe selecionado |
| Disparar cena | `Ctrl+Enter` | Dispara a cena selecionada |
| Criar cadeia de ações seguintes | `Ctrl+Shift+Enter` | Encadeia os clipes selecionados |
| Apagar clipe | `Del` | Esvazia o slot selecionado |
| Draw Mode | `B` | Um arrasto em uma faixa de automação desenha passos tão largos quanto a grade, ou à mão livre com a grade desligada ou `Alt` pressionado, como no Ableton Live. Também em `Opções` |

## Sets do Ableton Live

Quando você abre um set do Live, os clipes e cenas de Session dele vão para a grade de clipes, com as configurações de disparo. `Arquivo › Exportar › Set do Ableton Live (.als)` grava a grade de volta como clipes de Session. `Opções › Configurações gerais` tem `Clipes de sessão de sets do Live`, em que `Playlist, depois do arranjo` coloca esses clipes na Playlist.

## O layout Simple

`Exibir › Layout › Simples (BandLab)` é uma janela só com as faixas e a linha do tempo, no estilo do BandLab e do FL Studio Mobile, e serve bem para uma primeira música. `Exibir › Painel da faixa` mostra um painel sob a linha do tempo para a faixa selecionada, com as abas `Efeitos`, `Instrumento`, `Teclado` e `Editor`. Neste layout, o menu `Ajuda` tem `Tour da primeira música` e `Tela de boas-vindas...`, que oferece uma primeira música em sete passos, uma música de demonstração ou um projeto vazio. Veja [Layout simples](/wiki/simple-layout/).

`Letra`, `Notas` e `Igualar à referência...` no menu `Exibir`, e `Voz limpa` no menu de um insert do Mixer, existem em todos os layouts. No layout Simple, `Voz limpa` também está no menu de uma faixa.

## Voltar

Escolha `Exibir › Layout › Pattern (FL Studio)`. O layout de janelas que você tinha no layout Pattern volta, e as faixas de automação retornam à configuração que tinham antes. Os clipes da grade ficam no projeto.

## Bom saber

- Uma faixa que disparou um clipe fica em silêncio na Playlist até você apertar `Voltar à Playlist`. A opção `Devolver as faixas à Playlist quando o transporte parar` faz isso por você a cada parada.
- As teclas novas da grade (`B`, `Q`, `Ctrl+M`, `Ctrl+K` e outras) agem assim só no layout de lançamento de clipes. No layout Pattern elas mantêm o significado do FL Studio.
- Uma cena em 6/8 toca um compasso de três beats, porque o compasso conta semínimas.
- Existem ações seguintes para clipes, não para cenas.
- As faixas de automação ligadas à mão no layout de lançamento de clipes não são mantidas quando você volta.
- Com o layout Pattern selecionado, nada da grade é carregado.
- No layout de lançamento de clipes a música continua tocando depois do último clipe, como o Arrangement do Ableton Live, então os clipes lançados continuam tocando. Com a região de loop ligada, ela fica em loop. Os layouts Pattern e Simple voltam ao início no fim da música, como o FL Studio.

## Veja também

- [Playlist](/wiki/playlist/)
- [Vindo do Ableton Live](/wiki/coming-from-ableton/)
- [Importar projetos](/wiki/importing-projects/)
- [O que só o LYNX faz: layouts](/why/#workflows)

A terceira entrada é uma janela para a primeira música. Veja [Layout simples](/wiki/simple-layout/).
