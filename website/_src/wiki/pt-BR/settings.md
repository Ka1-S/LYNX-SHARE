---
source: d48e28015d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![A página General da janela Configurações, com as abas de página ao longo do topo](/assets/img/wiki/settings-general.webp)

A janela Configurações tem nove páginas: MIDI, Audio, General, Files, Theme, Project e Info, na ordem do FL Studio, e depois as próprias Ableton Link e LYNX extras. Uma versão com o Downloader ganha também a página Downloader. Project e Info pertencem ao projeto aberto e são salvas com ele; as outras páginas pertencem ao programa. Cada página tem a própria entrada no alto do menu `Opções`.

## Mudar uma configuração

1. Abra o menu `Opções` e escolha uma página, por exemplo `Configurações gerais...`.
2. Clique em outra aba ao longo do topo para ir a outra página.
3. Mude a configuração. Ela vale na hora, exceto o idioma e a fonte da interface, que valem quando o LYNX SHARE reinicia.
4. Para recomeçar uma página, clique em `Redefinir esta página` na parte de baixo da janela e confirme. `Desfazer` traz de volta por alguns segundos. O que torna a configuração sua permanece: o idioma e o estilo de layout, os dispositivos de áudio e MIDI, as ligações de controladores e os seus presets de tema salvos. As páginas Project, Info e Files não têm redefinição.

`F10` abre a página MIDI e `F11` a página Info.

## Áudio

`Opções › Configurações de áudio...`. Driver, dispositivos, taxa de amostragem, tamanho do buffer e gravação. [Configuração de áudio](/wiki/audio-setup/) descreve esta página. Em `Gravação`, `Formato do arquivo` agora também oferece `WAV 16 bits (a taxa de amostragem do dispositivo)`.

## MIDI

![A página MIDI: dispositivos de entrada, dispositivos de saída com sincronização mestre e sincronização externa](/assets/img/wiki/settings-midi.webp)

`Opções › Configurações de MIDI...`

| Opção | O que faz |
|---|---|
| Dispositivos de entrada | Cada dispositivo pode ser desligado, escutar só um canal MIDI e tocar um canal fixo do Channel Rack em vez dos selecionados |
| `Tipo de controlador` | Para cada dispositivo de entrada: `Detectar automaticamente`, `Controlador genérico` ou um perfil de controlador, como o Mackie Control. A linha ao lado informa a porta que recebe as luzes e o display |
| `Controlador MPE` | No fim da lista de canais MIDI de um dispositivo. Cada nota vem com seu próprio bend, timbre e pressão. Uma segunda caixa define os canais membros |
| `Atualizar lista de dispositivos` | Procura os dispositivos de novo e lê de novo os seus perfis de controlador |
| `Pasta de perfis de controlador` | Abre a pasta para os seus próprios perfis de controlador (`*.lynxctl`) |
| `Enviar sincronização mestre` | Envia MIDI clock com Song Position Pointer, ou MIDI Time Code, a um dispositivo de saída. `Deslocamento (ms)` envia mais tarde ou mais cedo |
| `Enviar all notes off` | Envia all notes off ao dispositivo na inicialização e depois de uma exportação |
| `Sincronizar com clock externo` | O LYNX SHARE segue o clock MIDI da entrada escolhida: tempo, start, continue, stop e posição |
| `Velocity` | Para notas de dispositivos MIDI: como tocada, suave, dura ou fixa |
| `Canal do modo performance` | Notas neste canal disparam clipes da Playlist no modo Performance |
| `Salto para marcador da música` | Notas neste canal levam a música a um marcador em vez de tocar |
| `Captura (modo takeover)` | Um controlador só move um parâmetro depois de alcançar o valor atual dele |
| `O pedal controla o fim das notas` | Ligado por padrão: os pedais de sustain e de sostenuto seguram as notas. Desligado, o pedal vai para os plugins |
| `Usar um controle de videogame` | Um controle de videogame comanda o transporte e pode ser vinculado como um controlador MIDI. Desligado por padrão |
| Vínculos | Os vínculos de controlador deste projeto, depois os globais, com `Remover vínculo` e `Remover todos` |

## Geral

`Opções › Configurações gerais...`

| Opção | O que faz |
|---|---|
| `Estilo de layout` | Layout Pattern (padrão), layout de lançamento de clipes ou layout Simple |
| `Modelo padrão`, `Projeto ao iniciar` | O modelo que abre com `Arquivo › Novo`, e o que abre na inicialização: `Projeto vazio`, `Modelo padrão` ou `Último projeto usado`. `Arquivo › Salvar como modelo...` adiciona os seus |
| `Clipes de sessão de sets do Live` | Para onde vão os clipes de sessão de um set do Live importado: a grade de clipes, ou a Playlist depois do arranjo |
| `Idioma`, `Fonte da interface` | Valem na próxima inicialização. A lista de fontes mostra cada fonte no próprio tipo de letra |
| `Tamanho da interface`, `Espaçamento dos menus` | Escala da interface inteira, e menus compactos ou confortáveis |
| `Formas de onda` | Limpas (a cor do clipe) ou em cores espectrais, opcionalmente com os canais estéreo separados |
| `Nomes das notas`, `Teclas pretas` | Nomes em inglês, germânicos ou em solfejo, com sustenidos ou bemóis |
| `Estilo dos plugins` | O visual das janelas de plugins embutidos: automático, ou um só estilo para todos os plugins |
| `Animações`, `Taxa de animação` | Animações da interface, e com que frequência o cursor de reprodução e os medidores se movem |
| `Animação mais lenta enquanto o LYNX SHARE está em segundo plano` | Windows e macOS: enquanto outro programa está em foco, o cursor de reprodução e os medidores se movem no máximo 30 vezes por segundo (ligado por padrão; economiza CPU) |
| `Desenhar com a GPU (Direct2D)` | Desligue se o driver gráfico travar ou a tela piscar |
| Inicialização | Tela de abertura, som de abertura e busca de plugins novos em segundo plano a cada início |
| Edição | Teclado do computador como piano, manter abertos os editores de canal, lembrar o tempo de busca, repetir em loop clipes de pattern esticados |
| `Destacar todos os plugins novos` | Ligado: a janela de um plugin que você adiciona abre destacada, sobre os painéis. Desligado (padrão): abre acoplada na janela principal |
| `Pintura monofônica no piano roll` | Ligado: a ferramenta Pincel substitui as notas sob cada nota nova, e Shift pinta por cima delas. Desligado: o contrário |
| `Selecionar automaticamente os módulos ligados` | Dar foco a uma janela de plugin seleciona a faixa dela no Mixer. Ligado por padrão |
| `Desativar a prioridade do teclado de digitação por padrão` | Para os plugins que você adicionar daqui em diante. Desligado por padrão |
| `Máximo de níveis de desfazer` | 25 a 1000 |
| `Gerenciar mensagens` | Em `Dicas e avisos`. As mensagens marcadas são mostradas. Desmarque uma para pular a pergunta dela |
| Cópia de segurança | Com que frequência uma cópia de segurança é salva, quantas são mantidas por projeto, e `Abrir pasta das cópias`. `Pedir nome e local ao salvar um projeto novo (a janela Salvar como do FL)` liga de novo a janela Salvar como depois de `Não mostrar isto de novo` |
| `Rodar plugins em processo separado` | Um plugin que trava não derruba o LYNX SHARE. Desligado por padrão |
| `Substituir plugins ausentes por equivalentes do LYNX SHARE` | Ligado por padrão. Quando um projeto usa um plugin de terceiros que não está instalado, o substituto do LYNX SHARE carrega com configurações equivalentes, se houver um. O projeto mantém o plugin original e volta a usá-lo quando ele for instalado |
| `Limitar o número de editores de plugin abertos` | No máximo 25 janelas de editor de plugin ficam abertas. Ligado por padrão |
| `Relatórios de falha` | Perguntar depois de uma falha ou travamento (padrão), sempre enviar ou nunca enviar |
| `Procurar atualizações automaticamente` | A busca de atualizações na inicialização, com `Procurar agora`. Quando a última busca automática falhou, uma linha embaixo dela diz quando e por quê |
| `Modo offline (nenhuma conexão de rede)` | Nenhuma busca de atualizações, envio de relatório de falha, download de modelo ou sessão ao vivo, a partir do momento em que você liga e a cada início. O título da janela diz `(offline)`, e os links da web são copiados em vez de abrir o navegador. `LYNX_OFFLINE=1` ou `--offline` ligam o modo por uma execução |

## Tema

`Opções › Tema (cores, fundo)...`

| Opção | O que faz |
|---|---|
| Caixa de tema | Escolhe um preset. `Importar...` e `Exportar...` leem e gravam arquivos `.lynxtheme`, `Salvar preset...` guarda o tema atual, `Tema padrão` coloca o tema padrão de volta |
| `Cor de destaque`, `Fundo`, `Área de trabalho` | As três cores de um tema. A cor da área de trabalho pode seguir o fundo automaticamente |
| Imagem da área de trabalho | Um PNG, JPEG ou GIF atrás das janelas, com `Ajuste da imagem`, `Opacidade da imagem` e `Escurecer a imagem` |
| Som de abertura | Um som seu de 30 segundos ou menos, ou o próprio do LYNX SHARE (`Som padrão`) |

## Arquivos

`Opções › Configurações de arquivos (pastas de busca)...`

| Opção | O que faz |
|---|---|
| Pastas de busca de samples ausentes | A janela Missing files procura nestas pastas e nas subpastas por conta própria |
| Pastas do Browser | Aparecem na lista de pastas do Browser e também são consultadas na busca de samples ausentes |
| Pastas de plugins | Examinadas em busca de plugins por `Opções › Procurar plugins` |

## LYNX extras

`Opções › Extras do LYNX...`. As adições próprias do LYNX SHARE num só lugar. Algumas que só mudam o visual vêm ligadas por padrão, assim como algumas pequenas adições: arquivos MIDI soltos na Playlist viram clipes de pattern, a alça de ganho do clipe fica à vista, novos projetos do layout Clip-launch ganham uma faixa de mixer para cada faixa, a lista Recent e uma linha por plugin nas listas de plugins, a prévia de MIDI, a conclusão com Tab e os Downloads recentes no Browser, e, no layout Clip-launch, o áudio solto segue o andamento. Duas das que vêm ligadas mudam o som: clipes de pattern esticados repetem o pattern e, no layout Simple, um loop solto recebe o andamento e o tom encontrados no áudio. As demais vêm desligadas. **FL-exact** desliga todos os extras, exceto dois que o FL Studio também tem: Esc fechando a janela em foco e a página inicial. **Recommended** devolve cada um ao seu padrão. Cada chave é a mesma configuração do menu ou da página que a linha dela cita, e a linha de cada uma que vem ligada diz isso.

| Opção | O que faz |
|---|---|
| `Medidor de loudness ao lado do Master (LYNX)` | Loudness de curto prazo e integrado (LUFS) e true peak do Master, com um botão Reset |
| `Mostrar só os inserts usados` | Esconde os inserts do Mixer que nada usa |
| `Manter ligações para inserts excluídos, em cinza (LYNX)` | Excluir um insert mantém os vínculos que iam para ele, para poderem ser conectados de novo |
| `Grupos do Mixer seguem a Playlist (LYNX)` | Os grupos do Mixer espelham os grupos de faixas da Playlist |
| `Faixas de automação` | A automação pode ficar em faixas sob uma faixa da Playlist |
| `Régua: compassos da música (LYNX)` | A régua do Piano Roll mostra os números dos compassos do ponto da música onde o pattern toca |
| `Mostrar o valor de um controle ao lado do mouse ao passar sobre ele (LYNX)` | O valor aparece ao lado do cursor, e não só na barra de dicas |
| `Após gravar em loop, só a última passagem toca` | As passadas anteriores ficam por baixo, mudas |
| `W mostra ou oculta a janela do dispositivo selecionado` | Uma tecla para a Device view |
| `Selecionar um dispositivo seleciona o insert dele no Mixer` | O Mixer acompanha o dispositivo escolhido na Device view |
| `Usar um controle de videogame` | A mesma chave da página MIDI |
| `Arrastar o cabeçalho de uma faixa move a faixa (LYNX)` | Ligado. Um arraste simples no cabeçalho de uma faixa da Playlist move a faixa. Desligado, só `Alt`+arrastar faz isso, como no FL Studio |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | Ligado. Arquivos de áudio ou MIDI copiados no seu gerenciador de arquivos são colados onde um arraste os colocaria: na Playlist, no Channel Rack ou no Browser |
| `Arrastar um slot de efeito para outro insert para copiá-lo (LYNX)` | Ligado. O nome de um slot arrastado para fora do painel de efeitos até uma faixa do mixer copia o efeito com as configurações dele |
| `Salvar como e Salvar em nova pasta de projeto usam a janela Salvar como (LYNX)` | Desligado. Em um projeto já salvo, Save as usa a janela Save as em vez da janela de arquivos |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | Ligado. Com vários canais selecionados no Channel Rack, o knob se move em cada um deles |
| `Knobs e botões de mudo de um canal selecionado mudam todos os canais selecionados (LYNX)` | Desligado. O mesmo sem `Shift`, também para um reset e para a chave de mudo, como no mixer do Ableton Live |
| `Downloads recentes no Browser (LYNX)` | Ligado. O Browser lista os arquivos de áudio que chegam à sua pasta Downloads, cada um com um botão `Analisar`, e um aviso oferece analisar um novo. Veja [Browser](/wiki/browser/#recent-downloads) |
| `Áudio solto no layout Clip-launch segue o tempo` | Ligado. O áudio solto no layout Clip-launch é ajustado ao andamento do projeto (Auto-warp), no mesmo passo de desfazer do ato de soltar |
| `Áudio solto na Playlist segue o tempo (layout Pattern, LYNX)` | Desligado. O mesmo no layout Pattern, onde o FL Studio deixa um clipe solto como está |

## Projeto

![A página Project: configurações de tempo, groove e afinação, base de tempo e opções da Playlist](/assets/img/wiki/settings-project.webp)

`Opções › Configurações do projeto (andamento, fórmula de compasso)...`

| Opção | O que faz |
|---|---|
| `Tempo e compasso` | Divisão de tempo (tempos por compasso, steps por tempo) ou uma fórmula de compasso tradicional (numerador e denominador) |
| `Tempo`, `Tempos por compasso` | O andamento do projeto e os tempos em um compasso |
| `Swing`, `Afinação master` | A quantidade global de swing e o pitch master em cents |
| `Crossfades automáticos` | Clipes de áudio sobrepostos em uma faixa fazem crossfade na sobreposição |
| `Fade padrão`, `Crossfade padrão` | Em `Fades e crossfades de clipes`: a duração e a forma dos fades que o LYNX SHARE acrescenta (5 ms, curva S ou reta) e dos crossfades dele (10 ms, curva S ou potência constante). São configurações suas, não do projeto |
| `Clipes de áudio importados e soltos recebem fade in e fade out (LYNX)`, `Clipes de áudio gravados recebem fade in e fade out (LYNX)`, `Um corte dá um fade às duas partes no ponto do corte (LYNX)` | Desligadas por padrão, já que o FL Studio não tem nenhuma delas. Também estão em LYNX extras |
| `Crossfade em um corte` | Sem crossfade, ou um à esquerda do corte, à direita dele ou centralizado nele |
| `Do FL (sem fades)` | Desliga todas as chaves e volta as durações e as formas ao padrão |
| `Crossfade do comp` | A duração do crossfade usada ao fazer comp de takes, em milissegundos |
| `Tocar notas truncadas nos clipes` | Uma nota que começa antes de um clipe de pattern toca a partir do início do clipe |
| `Declick rápido para grupos de corte` | Rampa mais rápida quando grupos de corte cortam notas |
| `Lei de panorâmica` | Circular (centro em 0 dB, +3 dB no lado para onde se faz o pan) ou Triangular (o lado mais alto mantém o nível). Para inserts do Mixer e canais Sampler |

## Personalizar

A janela `Personalizar` não é uma página das Configurações. Clique com o botão direito na barra de ferramentas e escolha `Personalizar barra de ferramentas...`, ou clique com o botão direito no cabeçalho de uma faixa da Playlist e escolha `Elementos do cabeçalho da faixa...`.

| Aba | O que faz |
|---|---|
| `Barra de ferramentas` | Quais painéis da barra de ferramentas aparecem, a ordem e a largura deles, e os seus próprios presets de barra |
| `Ações fixadas` | Os comandos que você fixou na barra de ferramentas a partir da paleta de comandos |
| `Cabeçalho da faixa` | Os controles que os cabeçalhos vinculados das faixas da Playlist mostram, e o volume como fader ou como knob |
| `Menus` | Escolha um menu principal ou um menu de clique direito, depois oculte, mova ou colora os itens dele e acrescente separadores. `Restaurar este menu` e `Restaurar todos os menus` voltam atrás. Um item oculto continua funcionando pela paleta de comandos e pelo atalho dele |

## Info

`Opções › Informações do projeto...`. Título, autor, gênero, link da web e comentários do projeto, e `Mostrar esta página ao abrir o projeto`. O rodapé mostra quando o projeto foi criado e o tempo de trabalho.

## Onde o LYNX guarda caches

O LYNX SHARE guarda algum trabalho em disco para que a próxima reprodução ou abertura seja mais rápida. Esses arquivos podem ser apagados a qualquer momento. Eles são refeitos quando preciso, e nenhum projeto depende deles, exceto um caso indicado abaixo.

| O quê | Onde | Tamanho |
|---|---|---|
| Cópias esticadas de samples (feitas quando você muda o andamento ou o tom) | Uma pasta chamada `LYNX-cache` na pasta temporária do sistema | Reduzida a 3/4 de 1 GB quando passa de 1 GB, os mais antigos primeiro |
| Cópias decodificadas de samples que não são WAV, para reprodução rápida | A mesma pasta `LYNX-cache` | Reduzida a 3/4 de 2 GB quando passa de 2 GB, os mais antigos primeiro |
| Imagens de forma de onda (`wavecache`) | Pasta de cache do LYNX SHARE (abaixo) | No máximo 600 arquivos; os mais antigos saem primeiro |
| Imagens de plugins para a lista de plugins (`plugin-thumbs`) | Pasta de cache do LYNX SHARE | Pequeno |
| Som extraído de um vídeo, M4A / AAC decodificado para WAV e bipes de ADR (`video-audio`, `adr`) | Pasta de cache do LYNX SHARE | Sem limite |

A pasta de cache do LYNX SHARE é `~/.cache/LYNX` no Linux (ou dentro de `$XDG_CACHE_HOME`), `~/Library/Caches/LYNX` no macOS, e a pasta de configurações `LYNX` no Windows (`%APPDATA%\LYNX`).

A redução roda uma vez por sessão, em segundo plano. Arquivos temporários restantes no cache de esticamento com mais de uma hora também são removidos.

Cuidado com um caso: quando você envia o som de um vídeo para a Playlist, o projeto aponta para o WAV extraído em `video-audio`. Não esvazie essa pasta enquanto um projeto a usar. `Arquivo › Reunir tudo e salvar` copia esses arquivos para dentro do projeto.

## Limpar um projeto

Estes comandos removem arquivos de um projeto, e perguntam antes:

| Comando | O que faz |
|---|---|
| `Arquivo › Excluir gravações não usadas e salvar...` | Apaga os takes deste projeto na pasta `Audio/Recorded` dele que nenhum canal ou clipe usa, e depois salva. Eles vão para a lixeira quando o sistema tem uma. Salve o projeto antes. Ao fechar um projeto que tem takes que ele não vai usar, o LYNX SHARE pergunta o mesmo |
| `Ferramentas › Macros › Remover clipes de áudio não usados` | Remove os clipes de áudio que não estão em nenhuma faixa da Playlist |
| `Arquivo › Reunir tudo e salvar` | Copia para dentro da pasta do projeto os arquivos que estão fora dela, e salva |

As cópias de segurança e os autosaves ficam na pasta `autosave` da pasta de configurações. O LYNX SHARE faz o rodízio deles sozinho.

Se um salvamento for interrompido, um arquivo oculto com nome como `.<project>_temp<letters>.lynx` pode ficar ao lado do projeto. É uma cópia parcial. Se o projeto em si abre normalmente, você pode apagá-lo.

## Bom saber

- A base de tempo é fixa em 960 ticks por semínima. Os projetos do FL Studio são convertidos para ela.
- As mudanças de fórmula de compasso ao longo da música não estão na página Project. Adicione um marcador de fórmula de compasso na régua da Playlist.
- `Rodar plugins em processo separado` vale para os plugins abertos dali em diante. Reabra o projeto para mover os outros.
- As configurações de atualização não existem na versão da Microsoft Store, porque a Store a atualiza.
- Os atalhos ficam em `Opções › Gerenciar atalhos...`, não em uma página de Configurações.
- Algumas chaves estão em menus, não nesta janela. `Baixa latência durante a gravação` fica no menu de opções de gravação ao lado do botão de gravar e no menu `Gravação em disco` do Mixer. `Estilo do teclado` fica no menu View do Piano Roll.
- A Plugin database é uma pasta, `Banco de plugins` na pasta `LYNX` dos seus documentos. Você pode organizá-la no gerenciador de arquivos.

## Veja também

- [Configuração de áudio](/wiki/audio-setup/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Atalhos](/wiki/shortcuts/)
- [Plugins](/wiki/plugins/)
- [Layouts](/wiki/layouts/)
