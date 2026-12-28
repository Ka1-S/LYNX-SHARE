---
source: a78af7eb3d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![A Playlist com clipes nas faixas](/assets/img/playlist.webp)

A Playlist é onde os patterns viram uma música. Ela guarda três tipos de clipes nas faixas: clipes de pattern, clipes de áudio e clipes de automação. Pressione `F5` para mostrar ou ocultar, e `Enter` para maximizar ou restaurar.

O transporte tem dois modos. O modo Pattern toca o pattern atual em loop. O modo Song toca a Playlist. Pressione `L` para alternar.

## Posicionar um pattern na música

1. Pressione `F5` para mostrar a Playlist.
2. No painel Picker, clique em um pattern. O Picker lista os patterns, áudios e automações do projeto, e o que você clica vira a fonte de clipes.
3. Pressione `P` para o Lápis.
4. Clique em uma faixa para posicionar o clipe. Mantenha o botão pressionado e arraste para ajustar a posição.
5. Pressione `B` para o Pincel e arraste ao longo de uma faixa para pintar clipes um depois do outro.
6. Pressione `L` para o modo Song e depois `Space` para tocar.

Arquivos de áudio podem ser arrastados do [Browser](/wiki/browser/) para a Playlist. `Ctrl+V` também cola arquivos de áudio ou MIDI que você copiou no Explorador de Arquivos, no Finder ou em um gerenciador de arquivos do Linux, no cursor de reprodução, na faixa selecionada (`Ctrl+V pastes files copied in the file manager (LYNX)`, ligado por padrão). `Arquivo › Importar › Arquivo de áudio...` também coloca arquivos ali.

## Ferramentas

![A barra de ferramentas da Playlist com a caixa de arranjo, as ferramentas e a caixa de grade](/assets/img/wiki/playlist-tools.webp)

As letras funcionam enquanto o piano do teclado de digitação (`Ctrl+T`) está desligado.

| Ferramenta | Tecla | O que faz |
|---|---|---|
| Lápis | `P` | O clique posiciona o clipe do Picker |
| Pincel | `B` | Arrastar pinta clipes um depois do outro |
| Borracha | `D` | Clicar ou arrastar exclui |
| Mudo | `T` | Clicar ou arrastar silencia ou reativa clipes |
| Faca | `C` | Arraste uma linha para cortar vários clipes; o clique corta naquele ponto |
| Laço | `E` | Arrastar desenha uma caixa de seleção. `Shift` acrescenta, ou tira quando o primeiro clipe que ele encontra já está selecionado |
| Zoom | `Z` | O clique aproxima, arrastar um intervalo aproxima até ele, o clique com o botão direito afasta |
| Ouvir | `Y` | Clicar ou arrastar toca a partir daquele ponto |
| Deslizar | `S` | Arrastar desliza o conteúdo do clipe dentro do clipe |

## Trabalhar com clipes

- Arraste um clipe para movê-lo. `Shift`+arrastar faz uma cópia.
- Arraste a ponta de um clipe para redimensioná-lo. Arrastar o início o apara, com o conteúdo ficando no lugar.
- O clique com o botão direito exclui um clipe. `Ctrl`+arrastar seleciona. No layout Pattern, `Ctrl`+clique seleciona um clipe sozinho e `Ctrl+Shift`+clique o adiciona à seleção ou o tira, como no FL Studio 2026. Os layouts de lançamento de clipes e Simple mantêm `Ctrl`+clique para isso.
- Dê um clique duplo em um clipe para abri-lo.
- O botão no canto superior esquerdo de um clipe abre o menu do clipe (tornar único, renomear e colorir, picotar e, para áudio: pitch, ajustar ao andamento, inverter).
- O menu de um clipe de áudio segue o layout do FL Studio em duas colunas. A coluna da esquerda tem a seção `Clipe de áudio` (`Pré-ouvir`, `Mudo`, `Renomear e colorir...`, `Mudar cor...`, `Cor aleatória`, `Mudar ícone...`, `Selecionar canal de origem`, `Configurações do canal`, `Tornar único`, `Selecionar todos os clipes semelhantes`, `Delete`, `Propriedades...`) e a seção `Região` (`Selecionar região`, `Picotar`). A coluna da direita tem `Sample` (`Tornar único como amostra`, `Editar sample`, `Extrair stems do sample`, `Detectar andamento`, `Ajustar ao andamento`), `Automação` (`Automatizar › Pan` ou `Volume`, `Crossfade com`) e `Fades` (`Redefinir fades`). Os itens próprios do LYNX SHARE, como `Dividir aqui`, `Reverso`, `Normalizar` e `Converter para MIDI`, vêm por último, abaixo de uma linha.
- `Automatizar › Pan` ou `Volume` cria um clipe de automação do mesmo comprimento do clipe de áudio, na faixa dele, para o pan ou o volume do ajuste Levels do canal.
- Mantenha `Alt` pressionado ao arrastar para ignorar a grade.
- Clipes de áudio têm alças de fade e um ganho de clipe que você arrasta para cima ou para baixo. Clique com o botão direito em uma alça de fade para abrir o menu dela, com `Criar crossfade`. Clique com o botão direito na alça de ganho para `Zerar ganho` e `Normalizar`.
- `Shift+M` liga o Stretch: redimensionar um clipe de áudio passa a esticar o áudio em vez de cortá-lo.
- Para manter um ponto do áudio no lugar enquanto você estica, clique com o botão direito no botão STRETCH e ligue `Esticar a partir da posição da música (LYNX)`. Coloque a posição da música dentro do clipe: um alfinete mostra o ponto na faixa estreita abaixo do título do clipe. Arraste uma batida dessa faixa até a linha da grade que você quer, de qualquer lado do alfinete, ou gire a roda do mouse sobre ela.
- Com zoom suficiente para um clipe de áudio mostrar suas amostras, a linha no meio dele fica mais fraca, para a onda ser lida sozinha. `Playlist › Exibir › Linha do meio nos clipes de áudio` também tem a linha do FL Studio e nenhuma linha.
- `Shift+Left` e `Shift+Right` movem os clipes selecionados um passo de grade, `Shift+Up` e `Shift+Down` uma faixa. `Alt+Left` e `Alt+Right` movem os clipes um pixel de tela no zoom atual, sem grade. Sem nenhum clipe selecionado, todos os clipes se movem.
- `Tornar único como amostra` no menu de um clipe de áudio dá ao clipe um arquivo novo com o que ele tocava, com o pitch, o stretch e o reverso já gravados no áudio.
- Um clipe de áudio com warp markers os mostra como pequenas bandeiras na borda de cima. Arraste uma bandeira para o lado para mover o marcador.

### Quando o Auto-warp erra o tempo

O Auto-warp lê o tempo primeiro do nome do arquivo (`loop_140bpm.wav`), senão do áudio. Só pelo áudio ele pode cair num tempo aparentado em vez do certo: metade ou o dobro (70 em vez de 140 BPM), ou dois terços ou três meios (um shuffle lido como reto). O clipe então toca duas vezes mais rápido, na metade da velocidade ou fora do tempo. Para corrigir, abra o clipe no editor de áudio (`Editar sample` no menu do clipe), ligue `Marcadores de warp › Mostrar marcadores de warp` no menu dele e clique com o botão direito na faixa de warp acima da onda, no primeiro tempo forte. Os mesmos comandos estão em `Marcadores de warp`:

- `Warp from here (start at … BPM)` faz o warp de novo, partindo do tempo do projeto. Ajuste antes o tempo do projeto ao tempo real do loop quando você o souber.
- `Warp … BPM from here` põe os marcadores direto no tempo do projeto, sem análise. Use para um loop tocado com metrônomo.
- `Warp as …-bar loop` encaixa o arquivo inteiro nesse número de compassos. Use para um loop que tem exatamente 1, 2, 4 ou 8 compassos.
- `Definir 1.1.1 aqui` move o início do compasso para o marcador quando o tempo está certo mas o clipe começa meio tempo fora.

`Remover todos os marcadores de warp` e `Ctrl+Z` devolvem o clipe a como ele estava.

## Menus Edit e Select

O menu da Playlist tem um submenu `Editar` e um `Selecionar`. `Editar` guarda os comandos de clipe: recortar, copiar e colar, `Deslocar para a esquerda`, `Deslocar para a direita`, `Deslocar para cima`, `Deslocar para baixo`, `Tornar único`, `Tornar único como amostra`, `Inserir espaço`, `Excluir espaço`, os comandos de mesclagem e as opções de fade. `Selecionar` tem `Selecionar pela fonte selecionada` (`Shift+C`), `Inverter seleção` (`Shift+I`), `Desmarcar` (`Ctrl+D`), os clipes mudos e os sobrepostos, e `Laço mágico`. Com `Laço mágico` ligado, mova o mouse em volta dos clipes, num laço, sem apertar botão, para selecioná-los.

## Faixas

No cabeçalho de uma faixa, o clique seleciona, `Ctrl`+clique adiciona ou remove, `Shift`+clique seleciona um intervalo e o clique com o botão direito abre o menu da faixa. `Shift`+roda move a faixa para cima ou para baixo. A luz da faixa a silencia (clique) ou a coloca em solo (`Ctrl`+clique ou clique com o botão direito). Arraste o divisor entre duas faixas para redimensionar uma, ou `Shift`+arrastar para redimensionar todas.

Um arraste simples no cabeçalho de uma faixa move a faixa para cima ou para baixo, com o grupo dela; arrastada para a direita ou para a esquerda, ela entra em um grupo ou sai dele. É `Arrastar o cabeçalho de uma faixa move a faixa (LYNX)` em Settings › LYNX extras, ligado por padrão. O FL Studio não faz nada com esse arraste, e com o extra desligado só `Alt`+arrastar move uma faixa. `Alt+Up` e `Alt+Down` movem as faixas selecionadas.

Com `Vincular faixas da Playlist às faixas do mixer` ligado, o mudo de uma faixa e o interruptor da faixa do mixer dela andam juntos: silenciar um silencia o outro, então os dois sempre mostram o mesmo estado.

`Exibir` no menu da Playlist escolhe o que os cabeçalhos das faixas mostram: `Mostrar controles nas faixas de áudio`, `Mostrar níveis nas faixas de áudio` e `Mostrar níveis nas faixas de instrumento`.

`Modo da faixa` no menu da faixa faz de uma faixa `Não atribuída`, uma `Faixa de áudio` ou uma `Faixa de instrumento`, como no FL Studio. `Faixa de áudio` lista `Nova(s) faixa(s) do mixer` primeiro e depois cada insert do mixer por número e nome. A escolha vale para todas as faixas selecionadas. `Faixa de instrumento` tem `Usar canal existente`, `Mais plugins...` e a lista de instrumentos do Channel Rack.

O `+` no canto superior esquerdo dos cabeçalhos de faixa abre as mesmas opções para uma faixa nova: `Adicionar faixa de áudio`, `Mais plugins...` e os instrumentos. Um clique com o botão direito em `+` adiciona uma faixa de áudio na hora.

## Pattern Blocks

Com `Blocos de pattern (projeto atual)` ligado no menu da Playlist, uma seção embaixo das faixas tem uma linha por pattern. Ali, o Lápis coloca um bloco e o arrasta ao longo da linha, o Pincel pinta blocos e a Borracha os exclui. O botão direito apaga com qualquer ferramenta.

## Régua, loop e marcadores

- Clique na régua para definir a posição da música.
- Arrastar com o botão direito, `Ctrl`+arrastar ou clique duplo seguido de arrastar na régua cria uma seleção de tempo, que também é o loop. `Shift`+arrastar a move.
- `Ctrl+Ins` insere a duração da seleção de tempo em todas as faixas, `Ctrl+Del` a remove.
- `Alt+T` adiciona um marcador. Clique em um marcador para saltar até ele.
- `Ctrl`+roda dá zoom, `Alt`+roda muda a altura das faixas.
- A tira acima da régua mostra a música inteira. Arraste-a para rolar, ou arraste as bordas da janela dela para dar zoom. Um clique simples ali não faz nada, então um clique que era para a régua não consegue mover a vista.

### Marcadores de arquivo em clipes de áudio

Um arquivo WAV pode trazer marcadores que outro programa colocou nele, como pontos de cue, regiões nomeadas, um loop e informações de andamento. O LYNX SHARE os lê quando o arquivo é um `.wav`:

- **Pontos de cue** aparecem como pequenas bandeiras no topo do clipe de áudio, com uma linha fina descendo pelo clipe: laranja para um marcador, azul para o início de uma região e um azul mais escuro para o fim dela. Os nomes vêm do arquivo. Aponte para uma bandeira e a barra de dicas a nomeia.
- **Regiões** são pontos de cue com duração. Clique com o botão direito no clipe e abra `Região › Selecionar região`: a lista tem `Inteiro` e cada ponto de cue pelo nome, e escolher um seleciona essa parte do clipe.
- `Copiar os marcadores do arquivo para a Playlist` no menu do clipe adiciona os marcadores do arquivo aos marcadores próprios da Playlist (`Alt+T` adiciona um à mão).
- O **loop** do arquivo (o primeiro no chunk `smpl`) vira o loop do sample. As informações de **andamento** (os beats `acid`) e a contagem de fatias do FL também são lidas.

Quando você exporta um WAV, as caixas `Informação de tempo`, `Marcadores de loop` e `Marcadores da playlist` da janela de exportação gravam isso de volta no arquivo: os marcadores da Playlist como pontos de cue com seus nomes, o loop e o andamento. Veja [Exportação](/wiki/exporting/).

O que não é lido: marcadores em outros tipos de arquivo (AIFF, FLAC, MP3 e assim por diante), em arquivos WAV cujo nome não termina em `.wav` ou em arquivos WAV de 64 bits (RF64); e a referência de tempo de broadcast e os dados `iXML`. Esses arquivos tocam, mas sem os marcadores.

## Automação

Clique com o botão direito em um knob ou fader e escolha `Criar clipe de automação`. O clipe aparece na Playlist. Com o Lápis, arraste os pontos dele e clique na curva para adicionar um. As lanes de automação sob as faixas são opcionais e vêm desligadas por padrão. Veja [Automação](/wiki/automation/).

Clique com o botão direito em um ponto para ver o menu dele. A lista `Modo` tem os 13 modos de curva do FL Studio para o segmento que termina nesse ponto: `Suavizar`, `Hold`, três curvas simples, três curvas duplas, `Meio seno`, `Escada`, `Escada suave`, `Pulso` e `Onda`. Um ponto novo usa o último modo usado. Os modos são lidos de arquivos .flp e gravados neles.

## Arranjos

A caixa de arranjo na barra de ferramentas alterna entre arranjos. Um projeto pode ter vários.

## Teclas

| Comando | Tecla | O que faz |
|---|---|---|
| Selecionar tudo | `Ctrl+A` | Seleciona todos os clipes |
| Copiar, recortar, colar | `Ctrl+C` / `Ctrl+X` / `Ctrl+V` | Copia, recorta ou cola clipes |
| Duplicar | `Ctrl+B` | Duplica a seleção |
| Excluir | `Del` | Exclui os clipes selecionados |
| Excluir com ripple | `Shift+Del` | Exclui os clipes selecionados e fecha os vãos |
| Edição ripple | `Shift+S` | Liga ou desliga a edição ripple |
| Silenciar, reativar | `Alt+M` / `Shift+Alt+M` | Silencia ou reativa os clipes selecionados |
| Mover clipes | `Shift+Left` / `Shift+Right` | Move os clipes selecionados um passo de grade |
| Mover para outra faixa | `Shift+Up` / `Shift+Down` | Move os clipes selecionados uma faixa |
| Ajuste fino de clipes | `Alt+Left` / `Alt+Right` | Move os clipes selecionados um pixel de tela, sem grade |
| Mover faixas | `Alt+Up` / `Alt+Down` | Move as faixas selecionadas para cima ou para baixo |
| Fatiar | `Ins` | Fatia o clipe sob o mouse na linha de grade mais próxima |
| Tornar único | `Ctrl+Shift+V` | Torna únicos os clipes selecionados |
| Mesclar | `Ctrl+G` | Mescla clipes de pattern |
| Stretch | `Shift+M` | Liga o Stretch ao redimensionar clipes de áudio |
| Inserir tempo | `Ctrl+Ins` | Insere a duração da seleção de tempo em todas as faixas |
| Excluir tempo | `Ctrl+Del` | Remove a seleção de tempo em todas as faixas |
| Adicionar marcador | `Alt+T` | Adiciona um marcador |
| Zoom | `PageUp` / `PageDown` | Aproxima ou afasta |
| Zoom para caber | `Shift+4` | Dá zoom para mostrar tudo |
| Maximizar | `Enter` | Maximiza ou restaura a Playlist |

## Bom saber

- A Playlist só é ouvida no modo Song. No modo Pattern, `Space` toca o pattern atual, seja o que for que estiver nas faixas.
- `Exibir › Layout › Lançamento de clipes (Ableton Live)` acrescenta uma grade de clipes e cenas ao lado da Playlist. É opcional. Veja [Layouts](/wiki/layouts/).
- Com vários clipes de automação sobrepostos em um mesmo controle, a escolha de qual deles toca pode diferir da do FL Studio (notas da versão 0.1.25).
- Como no FL Studio, um pattern toca a partir de um clipe de cada vez. Quando um clipe posterior do mesmo pattern começa, em qualquer faixa, o clipe anterior não inicia mais notas a partir dali. Clipes de patterns diferentes tocam juntos. Isso vale em projetos novos e em projetos do FL Studio. Um projeto .lynx salvo antes da 0.1.27 continua tocando todos os clipes por inteiro.
- Um andamento alterado por um controlador MIDI vinculado não redimensiona os clipes de áudio.
- No Linux, vídeo precisa do FFmpeg.

## Veja também

- [Channel Rack](/wiki/channel-rack/)
- [Automação](/wiki/automation/)
- [Gravação](/wiki/recording/)
- [Exportação](/wiki/exporting/)
- [Layouts](/wiki/layouts/)
- [Modos de stretch e warp](/wiki/stretch-and-warp-modes/)
