---
source: 9984128a33
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Todo canal do [Channel rack](/wiki/channel-rack/) tem uma janela de configurações. Uma faixa no topo reúne os controles do próprio canal. As abas à esquerda da faixa escolhem uma página: a página do instrumento, `Configurações de envelope / instrumento` para o Sampler e o synth, e `Funções diversas`, a página da chave inglesa. Cada canal tem uma janela. O título dela é o nome do canal, com o insert do Mixer entre colchetes.

## Abrir

- Clique no botão com o nome do canal no Channel rack. Clique de novo para fechar a janela.
- Clique com o botão direito no nome do canal. Um canal Sampler tem `Configurações do sampler (pitch, envelope, reverso)...`, o synth tem `Configurações do synth (osciladores, envelope, filtro)...`, e os outros canais que têm janela têm `Configurações do canal...`.
- `Funções diversas (polifonia, grupos de corte, arpejador)...` no mesmo menu abre a janela na página `Funções diversas`. Funciona para todos os canais.
- Solte um sample no rack: a janela do novo canal abre. Segure `Alt` ao soltar para deixá-la fechada.

Um canal com plugin hospedado abre a janela do próprio plugin. Para esse canal, `Funções diversas...` abre uma janela só com a página `Funções diversas`.

`Exibir › Alinhar todos os editores de canal` (`Shift+F12`) move todas as janelas de canal abertas para o lugar da que está em foco. Nos layouts Clip-launch e Simple, o item fica em `Exibir › Janelas e ferramentas`.

## A faixa de cabeçalho

| Parte | O que faz |
|---|---|
| `LIG.` | Liga ou desliga o canal (mute) |
| `PAN` | O pan do canal |
| `VOL` | O volume do canal |
| `PITCH` | Afina o canal dentro da faixa definida por RANGE. O valor aparece em cents |
| `EXTENSÃO` | Quantos semitons o knob PITCH alcança para cada lado, de 0 a 48. O padrão é 2 |
| `TRACK` | O insert do Mixer por onde o canal toca. Arraste ou use a roda para escolher outro. Clique duas vezes para mostrar esse insert no [Mixer](/wiki/mixer/). O menu do botão direito tem `Atribuir a uma faixa livre do mixer` |

Clique com o botão direito em um knob para abrir o menu de valor. PAN, VOL e PITCH podem ser automatizados. Segure o mouse sobre uma aba para ver o nome dela.

## A barra de título da janela

Quando a janela está acoplada à janela principal, a barra de título tem mais botões:

| Parte | O que faz |
|---|---|
| ▸ (`Menu do plugin`) | O menu do canal: `Piano Roll`, `Substituir`, `Excluir...`, os presets, `Renomear, cor e ícone...`, `Mudar cor...`, `Cor aleatória`, `Escala` e `Destacada`. Os itens que a janela não pode executar ficam acinzentados. A coluna `Canal` tem `Salvar estado do canal como...`, `Procurar estados de canal` e `Rotear para uma faixa do Mixer livre` (`Ctrl+L`) |
| Engrenagem (`Mostrar / ocultar o cabeçalho`) | Oculta ou mostra a faixa de cabeçalho. A janela de cada canal guarda a escolha |
| `-` (`Recolher à barra de título`) | Reduz a janela à barra de título. Clique de novo para ver a janela inteira. Na próxima vez, a janela abre do mesmo jeito |
| Nome do preset e setas | Mostrados nos instrumentos com presets. Clique no nome para ver a lista, ou avance com as setas |

Clique com o botão direito na barra de título para renomear o canal. `Escala` define o tamanho da janela: `Host` ou uma porcentagem. O tamanho é salvo com o projeto.

`Destacada` mostra se a janela flutua por conta própria em vez de ficar acoplada. É definido por `Destacar todos os plugins novos` em [Configurações](/wiki/settings/).

## As páginas

| Aba | Mostrada para | O que contém |
|---|---|---|
| `Configurações do sample` | Canais Sampler e canais de clipe de áudio | O sample e como ele toca (veja abaixo) |
| `Editor do plugin` | Outros instrumentos integrados | As configurações do próprio instrumento |
| `Configurações de envelope / instrumento` | O Sampler e o synth | Os envelopes de filtro e de pitch e os LFOs |
| `Opções do plugin` | Fruity Slicer e alguns outros engines do FL, no lugar de `Configurações de envelope / instrumento` | Os envelopes e LFOs da voz (Panning, Volume, Mod X, Mod Y, Pitch) e o filtro dela |
| `Matriz de modulação` | Braid | Qual envelope, LFO ou fonte MIDI move qual knob do Braid, e quanto |
| `Funções diversas` | Todos os canais | Níveis, polifonia, tempo, tracking, grupos de corte, arpejador, echo delay |

A janela do Sampler mantém um único tamanho em todas as abas. As outras janelas assumem o tamanho da aba que mostram.

## A página Sample

| Parte | O que faz |
|---|---|
| Linha `Arquivo` | O botão Load (`Carregar arquivo de sample... / Histórico de samples`), `Localizar o sample no Browser` e `Remover o sample` |
| `Conteúdo` | As opções de carregamento do FL, mantidas para projetos do FL, e o `Modo de declick` |
| `Reprodução` | `Deslocamento do início`, o `Início` e o `End` do loop, `Usar pontos de loop` e `Loop pingue-pongue` |
| `Esticamento de tempo` | `Pitch`, `Mult`, `Tempo` e a caixa `Modo`. Veja [Modos de esticamento e warp](/wiki/stretch-and-warp-modes/) |
| `Efeitos pré-calculados` | `Remover deslocamento DC`, `Normalizar`, `Reverso`, `Inverter polaridade`, `Fade estéreo`, `Inverter estéreo` e os knobs `Início smp`, `Duração`, `Entrada`, `Saída`, `Crossfade` e `Aparar` |
| Forma de onda | Clique nela para ouvir o sample. A roda dá zoom. Arraste o marcador de início e as linhas do loop. Clique com o botão direito para o menu, com `Recarregar`, `Salvar como...`, `Localizar o arquivo` e `Editar no editor de áudio` |

Soltar um sample do [Browser](/wiki/browser/) sobre a forma de onda substitui o sample do canal.

### Extras do LYNX

Sob a forma de onda, o grupo `Extras do LYNX` reúne os controles do Sampler para os quais a página do FL Studio não tem lugar: `Ganho`, `Attack`, `Decay`, `Sustain`, `Release`, `Cutoff`, `Ressonância`, o tipo de filtro (`Passa-baixa`, `Passa-banda`, `Passa-alta`, `Notch`), `Corta a si mesmo` (uma nota nova corta a anterior, bom para hi-hats e 808s), `Porta` e `Modulação (envelopes e LFOs)...`.

O canal de um clipe de áudio não tem o grupo `Reprodução` nem os LYNX extras, porque um clipe da Playlist toca o sample inteiro.

## A página Misc

| Seção | O que contém |
|---|---|
| `Ajuste de níveis` | Ajustes somados aos valores do cabeçalho: `Pan`, `Vol`, `Mod X`, `Mod Y` |
| `Polifonia` | `Máx.` (o máximo de notas ao mesmo tempo), `Slide` (o tempo de glide), `Porta` e `Mono` |
| `Tempo` | `Gate` (notas longas são cortadas nesse comprimento), `Shift` (atrasa as notas, até um step), `Swing` e `Porta completo` |
| `Acompanhamento` | `Vol` ou `Tom`, depois `Pan`, `Mod X`, `Mod Y` e `Médios`: como a velocity ou a tecla da nota move esses controles |
| `Grupo` | Duas caixas numéricas, `Corta` (o grupo que este canal corta) e `Por` (o grupo que corta este canal), e `Cortar a si mesmo`. Uma nota deste canal para os canais cuja caixa `Por` mostra o grupo da caixa `Corta` dele. `Cortar a si mesmo` é o mesmo botão que o `Corta a si mesmo` da página Sample |
| `Arpejador` | Seis botões de direção no título da seção (`Desligado`, `Up`, `Down`, `Sobe e desce`, `Sobe e desce (repetindo as pontas)`, `Aleatório`), os knobs `Tempo` (tempo do step) e `Gate`, as caixas numéricas `Extensão` e `Repetições`, `Slide` e a lista `Acorde` |
| `Delay de eco / modo gordo` | `Realim.`, `Pan`, `Mod X`, `Mod Y`, `Pitch`, `Tempo`, `Ecos`, `Pingue-pongue` e `Modo gordo` |
| `Nota raiz` | `Restaurar` (para C5), `Ativar afinação principal`, `Somar ao tom`, o controle deslizante `Afinação fina` (a partir do centro) e um teclado para escolher a nota raiz |

## Relacionados

- [Channel rack](/wiki/channel-rack/)
- [Modos de esticamento e warp](/wiki/stretch-and-warp-modes/)
- [Editor de áudio](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
