---
source: ad700686d1
review: export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
![A janela de exportação com WAV selecionado: intervalo, cauda e arquivos à esquerda, formato à direita, opções de mixagem embaixo](/assets/img/wiki/export.webp)

Tudo o que sai do LYNX SHARE passa por `Arquivo › Exportar`. Os formatos de áudio (WAV, MP3, OGG, FLAC, AIFF e M4A) compartilham uma só janela de exportação. MIDI, projetos do FL Studio, sets do Ableton Live, arquivos DAWproject e projetos zipados têm entradas próprias no mesmo menu. O formato `MID` da janela de exportação grava as notas como arquivo MIDI, sozinho ou ao lado do áudio (`Salvar também`), e `Arquivo › Exportar › Arquivo MIDI...` abre a janela com `MID` escolhido.

## Exportar a música como WAV

1. Escolha `Arquivo › Exportar › Arquivo Wave...`.
2. Deixe `Extensão` em `Song (Playlist)` e `Arquivos` em `Um arquivo (a mixagem)`.
3. Escolha um `Resolução`: 16 bits, 24 bits ou 32 bits (float).
4. Defina `Cauda` como `Deixar o restante`, para que reverbs e releases soem até o fim depois do último compasso.
5. Clique em `Exportar...`, escolha um nome e uma pasta e espere o render.
6. Ao terminar, o LYNX SHARE informa onde o arquivo foi parar e o nível de pico dele.

`Ctrl+R` abre a janela com o último formato que você exportou. `Ctrl+Shift+R` a abre em MP3.

## O que renderizar

| Opção | O que faz |
|---|---|
| `Extensão` | `Song (Playlist)`, `Pattern atual` ou `Seleção da Playlist` |
| `Tocar` | Quantas vezes o intervalo toca no arquivo, de `Uma vez` a 16 vezes |
| `Cauda` | `Cortar o restante` para exatamente no fim. `Deixar o restante` deixa o som soar até acabar. `Enrolar o restante` mistura a cauda no início, para loops |
| `Cauda máxima` | 3, 6, 12 ou 30 segundos. A cauda termina antes quando o som já sumiu |
| `Arquivos` | Um arquivo, ou stems (veja abaixo) |

## Formato de saída

Os botões escolhem o formato. O M4A só aparece onde o sistema tem um codificador AAC: no Windows e no macOS, não no Linux. `Salvar também` grava outros formatos a partir do mesmo render, com o mesmo nome.

| Formato | Opções |
|---|---|
| WAV | `Resolução`: 16 bits, 24 bits ou 32 bits (float). `Dither`: `Desligado`, `TPDF` ou `TPDF + noise shaping` |
| MP3 | `Taxa de bits`, constante |
| OGG | Taxa de bits |
| FLAC | `Resolução`, `Compressão` de `0 (mais rápida)` a `8 (menor arquivo)`, `Dither`. Sem perdas em todos os níveis |
| AIFF | `Resolução`: 16 bits ou 24 bits. `Dither` |
| M4A | `Taxa de bits`: 96, 128, 160 ou 192 kbps. AAC, gravado pelo codificador do sistema |

`Taxa` e `Canais` valem para todos os formatos. `Canais` é `Estéreo`, `Mono (os dois lados misturados)`, `Mono (só o esquerdo)` ou `Mono (só o direito)`.

## Opções de mixagem

| Opção | O que faz |
|---|---|
| `Normalizar (pico em 0 dB)` | Sobe ou desce o arquivo todo para que o pico mais alto chegue ao fundo de escala |
| `Efeitos do Master` | Desligado: os efeitos do insert Master ficam em bypass |
| `Efeitos dos inserts` | Desligado: os efeitos dos outros inserts ficam em bypass |
| `HQ para todos os plugins` | Os plugins usam a qualidade de render. Desligado: a exportação usa a qualidade da reprodução |
| `Aquecimento dos plugins` | Os plugins de terceiros processam um instante de silêncio antes de a exportação começar |
| `Desativar a polifonia máxima` | Tira o limite de vozes dos canais, para que nenhuma nota seja cortada |
| `Cortar o silêncio da compensação de atraso` | Remove o silêncio que a compensação de latência dos plugins acrescenta no início |
| `Informação de tempo`, `Marcadores de loop`, `Marcadores da playlist` | Só WAV: guardam no arquivo o tempo, o loop e os marcadores da Playlist |
| `Mostrar o(s) arquivo(s) ao terminar` | Abre o gerenciador de arquivos no resultado |

## Qualidade da exportação: o que pode soar diferente da reprodução

Uma exportação renderiza mais rápido que o tempo real e, com `HQ para todos os plugins` ligado (o padrão), alguns plugins nativos passam a um modo de renderização mais fino, como fazem no FL Studio. O arquivo pode então diferir um pouco do que você ouviu tocando. Estes são os que mudam:

| Plugin | Na exportação |
|---|---|
| Sampler, clipes de áudio, Slicex | Interpolação sinc de 32 pontos em vez da opção `Qualidade de reamostragem` (24 pontos por padrão) |
| Sytrus (também dentro do Vocodex) | A sobreamostragem de renderização do patch e tabelas mais finas: a maioria dos patches roda com 8 vezes de sobreamostragem |
| 3x Osc | A renderização HQ do FL Studio: os osciladores sem aliasing renderizam várias cópias com fases deslocadas |
| Fruity Granulizer | Sinc de 32 pontos em vez de 24 pontos |
| Wave Traveller | Um sinc de 256 taps em vez de uma curva de 6 pontos |
| Ogun | Qualidade 4, seja qual for a do patch |
| Love Philter | Duas vezes sobreamostrado, com passos mais finos |
| Fast Dist, a distorção do Fruit Kick, Fruity WaveShaper | A curva do shaper com interpolação; a chave HQ do WaveShaper é forçada a ligar |

Com `HQ para todos os plugins` desligado, a exportação usa a qualidade de reprodução de todos eles, então o arquivo bate com o que você ouviu. Uma exportação em tempo real (pelo hardware) sempre toca com a qualidade da reprodução.

Algumas coisas mudam em toda exportação, diga o `HQ para todos os plugins` o que disser:

- Sawer, SimSynth, Drumaxx e PoiZone renderizam nos passos do próprio FL Studio, de um tick do PPQ do projeto, como faz a renderização do FL Studio. Enquanto você toca, eles seguem o buffer de áudio.
- O LYNX SoundFont e o áudio do vídeo esperam os seus arquivos terminarem de carregar, então nada fica de fora no início.
- Samplers que mantêm o pitch ao serem esticados recebem um pitch shifter para todas as vozes de uma vez, então nenhuma nota começa atrasada.

## Dither

O `Dither` acrescenta um ruído minúsculo antes de as amostras serem arredondadas para 16 ou 24 bits. Ele transforma o erro de arredondamento, que seguiria a música e pode soar como um zumbido áspero em fades baixos, num chiado constante bem abaixo da música.

| Escolha | O que faz |
|---|---|
| `Desligado` | As amostras são só arredondadas. Escolha quando o arquivo vai para outro programa que trabalha com mais bits |
| `TPDF` | Ruído triangular de ±1 passo do último bit, o dither padrão. O chiado é plano em todo o espectro |
| `TPDF + noise shaping` | O mesmo ruído, com o erro de arredondamento empurrado para as frequências mais altas, onde o ouvido é menos sensível. É o padrão |

O dither só se aplica a WAV, FLAC e AIFF de 16 e 24 bits. Arquivos de 32 bits float guardam cada valor exatamente, e os codificadores de MP3, OGG e M4A fazem o próprio arredondamento. O ruído do dither sempre começa do mesmo jeito, então duas exportações da mesma música são idênticas.

## Qualidade de reamostragem

Um sample tocado em outro pitch, ou numa taxa de amostragem diferente da sua, precisa ser lido entre os valores guardados. `Configurações › Áudio › Qualidade de reamostragem` escolhe como, como faz a opção do FL Studio: `Linear de 2 pontos` e `Hermite de 6 pontos` são as mais leves, as opções `sinc` são mais limpas, e quanto mais pontos, menos aliasing em pitches altos, mas mais CPU. O padrão, sinc de 24 pontos, é o do FL Studio. De 64 pontos para cima, o custo de CPU cresce muito durante a reprodução.

A opção vale para a reprodução. Com `HQ para todos os plugins` ligado, uma exportação usa sinc de 32 pontos, como faz a renderização do FL Studio. Com ele desligado, a exportação usa a opção.

## Stems e faixas

![A janela de exportação em FLAC com um arquivo por insert do mixer, nove arquivos no total](/assets/img/wiki/export-flac-stems.webp)

`Arquivos` tem três modos de stems:

- `Um por insert do Mixer (stems)`: um arquivo para cada insert que recebe som.
- `Um por canal (stems)`: um arquivo para cada canal que toca.
- `Um por canal, só instrumentos (sem envios nem buses)`.

Marque `Também a mixagem completa` para ter a mixagem ao lado dos stems. A linha de baixo mostra quantos arquivos serão gravados.

Quando a música tem seções na faixa Sections, `Um arquivo por seção` a corta nas seções e dá a cada arquivo o nome da sua seção. Com stems, cada seção recebe o seu próprio conjunto. O botão ao lado (no começo, `Todos`) abre a lista de seções: desmarque as que você não quer como arquivo. As marcações são salvas com o projeto. Para escolher os nomes, ponha `$section` no nome do arquivo: só `$section` dá `Rain.wav` e `Door.wav`, e uma segunda seção chamada Rain vira `Rain 2.wav`. Com `Vídeo (MP4)` marcado, cada seção também recebe o seu próprio vídeo. Uma seção sem clipe de vídeo não recebe nenhum, e a mensagem no final diz qual é. Com `Cauda` em `Deixar o restante`, o som de uma seção continua soando depois do fim dela, e o vídeo continua pelo mesmo tempo, já com a imagem da próxima seção. Escolha `Cortar o restante` para um vídeo que termina exatamente junto com a sua seção.

`Arquivo › Exportar › Todas as faixas da Playlist` e `Todos os grupos de faixas da Playlist` gravam um arquivo por faixa da Playlist ou por grupo. No menu do Mixer, `Gravação em disco › Renderizar as faixas armadas em arquivo(s) WAV...` (`Alt+R`) abre a janela de exportação só para os inserts armados.

## Converter muitos arquivos de uma vez

`Ferramentas › Converter arquivos de áudio...` transforma arquivos de áudio ou pastas inteiras em WAV, AIFF, FLAC, MP3, OGG ou M4A, sem um projeto. O M4A só existe no Windows e no macOS.

1. Solte arquivos ou pastas na janela, ou use `Adicionar arquivos...`.
2. Escolha o formato em `Converter para` e se os arquivos novos vão `Ao lado de cada arquivo de origem` ou `Em uma pasta só`.
3. Clique em `Converter`.

Os arquivos de origem nunca são alterados, e nenhum arquivo existente é substituído: em `Se já existir`, você escolhe entre `Adicionar um número` e `Pular o arquivo`. `Manter tags, marcadores e loops` leva tudo isso junto quando o formato novo consegue guardar. `Nível`, `Silêncio nas pontas` e `Fade in e fade out` não mudam nada até você ajustá-los.

Se um arquivo não puder ser convertido, a lista diz por quê. No Browser, clique com o botão direito em um arquivo ou uma pasta e escolha `Converter...`.

## Outras entradas do menu Exportar

| Comando | Tecla | O que faz |
|---|---|---|
| `Arquivo MIDI...` | `Ctrl+Shift+M` | Grava as notas como um arquivo MIDI padrão (`.mid`) |
| `Masterizar...` | `Ctrl+Alt+M` | Renderiza o projeto e masteriza até um alvo de loudness em LUFS, no seu computador |
| `Pacote de loops zipado...` | nenhuma | O projeto e todos os samples que ele usa em um só `.zip`, como o pacote zipado de loop do FL Studio |
| `Arquivos de dados do projeto...` | nenhuma | Copia todos os arquivos que o projeto usa para uma pasta que você escolhe; o projeto continua usando os próprios arquivos |
| `Projeto do FL Studio...` | nenhuma | Um `.flp`, ou um pacote zipado de loop com todos os samples |
| `Set do Ableton Live (.als)...` | nenhuma | Um set para o Live 12 ou Live 11 |
| `DAWproject (.dawproject)...` | nenhuma | Um projeto para o Bitwig Studio, o Studio One, o Cubase e outros programas que leem DAWproject |
| `Para outros apps...` | nenhuma | Uma pasta com stems, arquivos MIDI, um set do Live, um projeto do FL Studio, a mixagem final e um README, zipada se você quiser |
| `Ossos do projeto...` | nenhuma | Presets e pontuações de canais e efeitos, em uma pasta |

## Exportar para o FL Studio, o Ableton Live e o DAWproject

O `.flp` é um projeto do FL Studio 2026. Samplers, clipes de áudio, geradores e efeitos próprios do FL Studio, plugins de terceiros, patterns, a Playlist, o Mixer e a automação passam com as suas configurações. Para o que o FL Studio não tem, você escolhe entre `Renderizar em áudio (soa igual)` e `Usar o plugin do FL mais próximo (continua editável, pode soar diferente)`. Com a segunda escolha, os instrumentos só do LYNX ficam de fora. Os moduladores que seguem a posição da música viram clipes de automação: um LFO sincronizado vira o LFO de clipe do FL Studio, e passos, fontes aleatórias e macros viram pontos. Seguidores, envelopes, keytrack e velocity ficam de fora. Um relatório lista o que foi renderizado, substituído ou deixado de fora. Os detalhes estão em [Vindo do FL Studio](/wiki/coming-from-fl-studio/).

O `.als` contém uma faixa MIDI por canal, faixas de áudio, grupos, retornos, sends, racks e Drum Racks, plugins VST2 e VST3 com o estado deles, marcadores e automação de volume, pan e tempo. Os instrumentos e efeitos próprios do LYNX SHARE não são convertidos, mas as faixas e notas deles são mantidas. O Helix é a exceção: ele vira o Wavetable do Live. A automação de parâmetros de efeito e as rotas de insert para insert são descartadas. Os detalhes estão em [Vindo do Ableton Live](/wiki/coming-from-ableton/).

O `.dawproject` contém faixas, pastas, clipes, notas, áudio com seus marcadores de warp, automação, andamento, marcadores, o mixer com sends e plugins VST3, VST2 e CLAP com o estado deles. Os instrumentos e efeitos próprios do LYNX SHARE são gravados de um jeito que o LYNX SHARE consiga abri-los de novo. A grade de clipes, outros arranjos e alguns detalhes por nota ficam de fora, e um relatório lista o que ficou de fora.

`Arquivo › Salvar uma cópia como projeto do FL Studio Mobile (.flm)...` grava um `.flm` para o FL Studio Mobile e copia os samples para uma pasta `<name> Samples` ao lado. Antes de salvar, uma janela lista o que a cópia perde, como em `Arquivo › Salvar uma cópia para um LYNX mais antigo...`. O `.flm` mantém as notas e os patterns (o FL Studio Mobile tem um pattern por faixa), o andamento, os tempos por compasso, a tonalidade e o conjunto de acordes, os níveis, o pan, o mute e o solo do mixer e os envios para barramentos, os instrumentos próprios do FL Studio Mobile (MiniSynth, SuperSaw, GMSynth e Transistor Bass, e o MiniSynth e o Transistor Bass do FL Studio), os samplers de bateria como um drum kit, as Layers como um rack com vários instrumentos, cada efeito Pocket (FLM) com seu mix e os clipes de áudio com nível, pan, afinação e reverso. Ele também grava o DW Sampler (com suas zonas) e o 3x Osc, e clipes de automação do nível e do pan do mixer, dos efeitos Pocket (FLM) e dos valores próprios do DW Sampler e do GMSynth. Os outros instrumentos (por enquanto também o Slicer e o SoundFont Player do FL Studio Mobile) mantêm suas notas no MiniSynth do FL Studio Mobile, e os efeitos sem módulo FLM e a automação de outros destinos, como os knobs dos próprios synths e plugins de terceiros, ficam de fora; tudo é listado.

## Bom saber

- `Dither` fica esmaecido no MP3, no OGG, no M4A e no WAV de 32 bits, e as opções de tempo e marcadores ficam esmaecidas em todos os formatos menos o WAV.
- Com `Seleção da Playlist` e nenhuma seleção na Playlist, a música inteira é renderizada. A janela avisa.
- Se o insert Master estiver mudo, a janela avisa que o arquivo ficará silencioso.
- `Vídeo (MP4)` em `Salvar também` só aparece quando o projeto tem um vídeo em uma faixa ligada, e precisa do FFmpeg. Ele grava as suas faixas de vídeo como a janela de vídeo as mostra, com a mixagem como som: a faixa de cima primeiro, preto onde não há clipe. O som dos próprios arquivos de vídeo fica de fora, como quando o LYNX SHARE toca. Para usá-lo, clique com o botão direito no clipe e escolha `Extrair o som para um clipe de áudio`. Com `Song (Playlist)`, o vídeo continua até o fim do seu último clipe, em silêncio depois que a música acaba. Ele não é gravado para um único pattern, stems ou uma exportação em tempo real; a janela avisa ao lado da caixa.
- `Renderizar pelo hardware em tempo real` só aparece quando o projeto tem um insert de hardware ativo. Essa exportação leva o tempo da música.
- Excessos: arquivos de 16 e 24 bits e MP3, OGG e M4A cortam no fundo de escala (0 dBFS) qualquer amostra acima dele, o que pode soar áspero. Um WAV de 32 bits float mantém os excessos, então dá para abaixá-lo depois sem estrago. Veja [Headroom e excessos](/wiki/mixer/#headroom-and-overs).
- Testes de nulidade: duas exportações do mesmo projeto são idênticas, amostra por amostra. O Fruity Reeverb 2 soma uma constante de 10⁻²⁰ (cerca de −400 dB) dentro do seu tanque para que a cauda não deixe a CPU lenta (números denormais), então, num trecho silencioso, um teste de nulidade contra outra renderização pode mostrar um resíduo desse tamanho. Ele fica muito abaixo de tudo o que um arquivo consegue guardar.
- A renderização em áudio, em que um insert é convertido em clipe de áudio, toca cerca de 5 dB mais alto que o insert que ele substitui nesta versão.
- Para levar um projeto para outro computador, `Arquivo › Reunir tudo e salvar` copia para a pasta do projeto os samples e gravações que estão fora dela (`Arquivo › Sempre reunir e salvar` faz isso a cada salvamento), e `Arquivo › Exportar › Pacote de loops zipado...` põe o projeto e todos os arquivos que ele usa num único `.zip`.

## Veja também

- [Formatos de arquivo](/wiki/file-formats/)
- [Linha de comando](/wiki/command-line/)
- [Vindo do FL Studio](/wiki/coming-from-fl-studio/)
- [Vindo do Ableton Live](/wiki/coming-from-ableton/)
- [Mixer](/wiki/mixer/)
