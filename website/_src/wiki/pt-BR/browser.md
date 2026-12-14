---
source: 39fa82e8c1
---
![O Browser à esquerda, com as três abas, a caixa de busca, a árvore de pastas e a faixa de pré-escuta](/assets/img/wiki/browser-tree.webp)

O Browser lista suas pastas de samples, o conteúdo do projeto atual e os plugins que o LYNX SHARE conhece. Pressione `Alt+F8` para mostrar ou ocultar. `F8` sozinho abre o seletor de plugins, uma vista separada em tela cheia com todos os instrumentos e efeitos.

## Carregar um sample no projeto

1. Pressione `Alt+F8` para mostrar o Browser.
2. Na aba `TUDO`, clique em uma pasta para abri-la.
3. Clique em um arquivo de áudio para ouvi-lo. `Up` e `Down` percorrem os arquivos e tocam cada um.
4. Arraste o arquivo para o [Channel Rack](/wiki/channel-rack/) para criar um novo canal com o sample, ou clique nele com o botão direito e escolha `Abrir num canal novo`.
5. Ou arraste o arquivo para a [Playlist](/wiki/playlist/) para criar um clipe de áudio.

## Abas

| Aba | Mostra |
|---|---|
| ALL | O projeto atual, o Banco de plugins e todas as pastas de samples |
| PROJECT | Só o que o projeto atual usa: patterns, efeitos, geradores, automação, arquivos de áudio |
| STARRED | Os arquivos e pastas que você marcou com estrela (clique com o botão direito e escolha `Favoritos`) |

## Navegar e pré-ouvir

- Clique em uma pasta para abri-la ou fechá-la. Clique com o botão direito para ver um menu (recolher tudo, mostrar no gerenciador de arquivos).
- Clique em um arquivo de áudio para ouvi-lo. A faixa de pré-escuta abaixo da lista mostra a forma de onda. Clique na faixa para ouvir o arquivo de novo, ou arraste a partir dela como se fosse o próprio arquivo.
- O painel acima da faixa de pré-escuta mostra a data, o tamanho e o caminho do arquivo selecionado.
- Todo arquivo de áudio que o LYNX SHARE consegue carregar é listado: WAV, AIFF, FLAC, OGG, Opus, áudio WebM / Matroska, MP3, WavPack, M4A e AAC. O filtro `Áudio` e o menu Tipos de arquivo usam a mesma lista.

## Usar um sample

| Ação | O que faz |
|---|---|
| Clique duplo | Toca o arquivo de novo, como no FL Studio. Ele cria um novo canal com o sample com o extra do LYNX `Clique duplo num sample no Browser o adiciona num canal novo (LYNX)`, e sempre no layout de lançamento de clipes |
| Botão direito › `Abrir num canal novo` | Novo canal com o sample |
| Arrastar para o Channel Rack | Novo canal, ou solte sobre uma linha para carregar o sample ali |
| Arrastar para a Playlist | Clipe de áudio |
| `Enter` | Carrega o arquivo no canal selecionado |
| `Shift+Up` / `Shift+Down` | Vai para o arquivo anterior ou seguinte e o carrega no canal selecionado |

O último atalho permite testar samples diferentes no próprio lugar enquanto o pattern toca.

O menu do botão direito de um sample também tem `Enviar para a Playlist como clipe de áudio`, `Abrir num novo canal Sampler`, `Abrir num novo canal Fruity Granulizer`, `Abrir num novo canal Fruity Slicer`, `Abrir num novo canal Slicex` e `Analisar sample...` (abaixo).

## Outros tipos de arquivo

- **Projeto**: o clique duplo o abre.
- **Arquivo MIDI**: o clique duplo o abre como projeto.
- **SoundFont ou SFZ**: o clique faz a pré-escuta, o clique duplo cria um canal LYNX Soundfont (ou o carrega no canal selecionado). Para um `.sf2` ou `.sf3`, botão direito › `Abrir no DirectWave` abre o preset como um novo canal DirectWave e `Enviar para o DirectWave selecionado` o carrega no canal DirectWave selecionado.
- **Instrumento do DirectWave, GigaStudio ou Kontakt** (`.dwp`, `.dwb`, `.gig`, `.nki` sem proteção): o clique duplo, ou botão direito › `Abrir num canal novo`, cria um canal DirectWave com ele, e `Enviar para o canal selecionado` o carrega no canal DirectWave selecionado. Um `.gig` com vários instrumentos pergunta qual usar. Bibliotecas do Kontakt protegidas são recusadas.
- **Preset de Mixer**: o clique duplo o carrega nos inserts selecionados do Mixer, ou arraste-o para um insert.
- **Preset de efeito**: arraste-o para um insert do Mixer.

## Banco de plugins

A entrada Banco de plugins lista os instrumentos e efeitos embutidos do LYNX SHARE e os plugins instalados. `Shift+F8` vai direto a ela.

- Dê um clique duplo em um instrumento para adicioná-lo como novo canal, ou arraste-o para o Channel Rack.
- Dê um clique duplo em um efeito para adicioná-lo ao insert selecionado do [Mixer](/wiki/mixer/), ou arraste-o para um insert ou um slot de efeito.
- Clique com o botão direito em um plugin e escolha `Renomear...` para renomeá-lo. Isso não tem tecla por padrão: `F2` é a tecla do FL Studio para o resultado de busca anterior.
- Clique com o botão direito em um plugin e escolha `Mover para a pasta` para organizar os plugins em pastas. O menu de slot do Mixer e o menu de adicionar do Channel Rack passam então a listar cada pasta de nível superior.
## Analisar um sample

![O painel Analisar sample: andamento, tom, duração em compassos e loudness de um loop, com botões para usá-los no projeto](/assets/img/wiki/analyse-sample.webp)

`Ferramentas › Analisar sample...` abre um painel que lê um arquivo de áudio e diz como usá-lo no projeto. Ele também abre pelo menu do botão direito de um sample no Browser, pelo menu de um clipe de áudio na Playlist, pelo menu de um canal do Channel Rack e pelo botão `Analisar` de um download recente. Solte um arquivo ou um link no painel, ou clique em `Abrir arquivo...`.

| Linha | O que mostra |
|---|---|
| `Tempo` | O andamento em BPM e o grau de certeza da leitura, a partir dos dados de andamento do arquivo, do nome dele ou do áudio. ÷2 e ×2 corrigem uma leitura na metade ou no dobro da velocidade |
| `Tom` | O tom com o código Camelot e o tom relativo, e o tom e a escala a definir no NewTone ou no Auto-Tune |
| `Duração` | A duração em compassos no andamento do projeto e no andamento do próprio arquivo |
| `Volume` | O loudness integrado (LUFS) e o true peak |

- `Usar no projeto` define o andamento e o tom do projeto como os do sample (os marcados; um passo de desfazer cada um).
- `Ajustar ao andamento do projeto` ajusta o clipe ao andamento do projeto mantendo o pitch dele (Auto-warp). Um arquivo é primeiro adicionado à Playlist.
- Arraste a forma de onda para a Playlist ou para o Channel Rack, ou use `Enviar para a Playlist`, `Editar no editor de áudio...`, `Anotações...` (Converter para MIDI) e, para um clipe da Playlist, `Stems...`.

A análise roda em segundo plano e fica guardada para cada arquivo, então ao abri-lo de novo os valores aparecem na hora.

## Downloads recentes

A entrada `Downloads recentes`, depois do Banco de plugins, lista os arquivos de áudio que chegaram à sua pasta Downloads nos últimos 30 dias, os mais novos primeiro, e os arquivos salvos por `Baixar áudio de um link...`. Downloads inacabados ficam de fora. Aponte para um arquivo e clique em `Analisar` para abri-lo no painel de análise.

A pasta só é monitorada depois que você abre a entrada pela primeira vez, com as notificações de mudança do sistema. Quando chega um novo arquivo de áudio, um aviso oferece analisá-lo. Clique com o botão direito na entrada para `Abrir a pasta Downloads`, `Abrir a pasta Downloaded do LYNX`, `Baixar áudio de um link...` e `Hide Recent downloads (Settings › LYNX extras)`. A chave é `Downloads recentes no Browser (LYNX)` nos extras do LYNX, ligada por padrão.

## Baixar áudio de um link

`Ferramentas › Baixar áudio de um link...`, o campo `Baixar de um link` do painel de análise ou um link solto no painel salvam um arquivo da web em `Documents/LYNX/Downloaded`, listam-no em Downloads recentes e o analisam.

- Aceita links diretos para arquivos de áudio (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` e os outros tipos de áudio) e itens do Internet Archive, dos quais pega o primeiro arquivo de áudio original.
- Todo o resto é recusado: baixe com o seu navegador e o LYNX SHARE o lista em Downloads recentes.
- Um arquivo que se revela não ser áudio é apagado. Nada é baixado no modo offline, e nada é sobrescrito.

Baixe e use apenas áudio sobre o qual você tenha direitos: a responsabilidade é sua, assim como seguir os termos do site.


## A aba PROJECT

Os patterns listados aqui podem ser clicados para torná-los o pattern atual, abertos com clique duplo no [Piano Roll](/wiki/piano-roll/), ou arrastados para a Playlist. A seção do projeto atual também lista o histórico de desfazer: clique em um passo para voltar a ele.

## Busca

Pressione `Ctrl+F` para colocar o cursor na caixa de busca. Ela pesquisa na pasta selecionada (ou em todas as pastas) e abaixo. Na aba PROJECT, pesquisa os itens do projeto.

Todas as palavras precisam coincidir. A caixa também aceita `OR`, um sinal de menos para excluir uma palavra e curingas `*`:

```
kick -loop
snare OR clap
hat*.wav
```

As pastas são indexadas em segundo plano. `Atualizar o índice de busca` no menu do Browser reconstrói o índice.

## Suas próprias pastas

Use `Adicionar pasta` na lista de pastas do Browser para adicionar uma pasta de samples, projetos ou SoundFonts. As pastas de busca ficam em `Opções › Configurações de arquivos (pastas de busca)`.

## Teclas

As setas, `Enter`, `F2` e `F3` exigem que o Browser esteja com o foco.

| Comando | Tecla | O que faz |
|---|---|---|
| Mostrar o Browser | `Alt+F8` | Mostra ou oculta o Browser |
| Seletor de plugins | `F8` | Abre o seletor de plugins em tela cheia |
| Banco de plugins | `Shift+F8` | Vai direto à entrada Banco de plugins |
| Busca | `Ctrl+F` | Coloca o cursor na caixa de busca |
| Percorrer e pré-ouvir | `Up` / `Down` | Seleciona o arquivo anterior ou seguinte e o toca |
| Fechar pasta | `Left` | Fecha uma pasta ou vai para a pasta pai |
| Abrir pasta | `Right` | Abre uma pasta |
| Carregar | `Enter` | Carrega o arquivo no canal selecionado |
| Percorrer e carregar | `Shift+Up` / `Shift+Down` | Vai para o arquivo anterior ou seguinte e o carrega no canal selecionado |
| Resultado de busca anterior | `F2` / `Shift+F3` | Seleciona o item anterior que corresponde à busca |
| Próximo resultado de busca | `F3` | Seleciona o próximo item que corresponde à busca |
| Recolher a estrutura | `Ctrl+Up` | Fecha todas as pastas |

## Bom saber

- Remover uma pasta da lista não a apaga do disco.
- `F8` e `Alt+F8` são coisas diferentes. `F8` é o seletor de plugins, `Alt+F8` é o Browser.
- Os resultados da busca vêm de um índice construído em segundo plano. `Atualizar o índice de busca` no menu do Browser o reconstrói.
- `Enter` carrega o arquivo no canal selecionado. Um clique duplo em um sample só toca a pré-escuta, a menos que o extra do LYNX `Clique duplo num sample no Browser o adiciona num canal novo (LYNX)` esteja ligado (o layout de lançamento de clipes sempre o adiciona).

## Veja também

- [Channel Rack](/wiki/channel-rack/)
- [Plugins de terceiros](/wiki/plugins/)
- [Formatos de arquivo](/wiki/file-formats/)
- [Desfazer e histórico](/wiki/undo-history/)
- [Instrumentos e efeitos](/instruments-and-effects/)
