---
source: 87922c9b71
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![O layout de lançamento de clipes: uma grade de clipes com cenas ao lado da Playlist](/assets/img/cliplaunch.webp)

O LYNX SHARE começa no layout Pattern: um Channel Rack, patterns e uma Playlist. O layout de lançamento de clipes é opcional e acrescenta uma grade de clipes com cenas ao lado da Playlist. O LYNX SHARE lê e grava sets `.als`. Não tem nenhuma ligação com a Ableton.

Esta página serve também para quem usa o Bitwig Studio: a grade de clipes funciona do mesmo jeito, e os arquivos DAWproject do Bitwig (`.dawproject`) abrem com `Arquivo › Abrir...` e são gravados por `Arquivo › Exportar › DAWproject (.dawproject)...`.

## Seus primeiros passos

1. **Escolha o layout.** Na primeira vez que o LYNX SHARE abre, um cartão de boas-vindas pergunta de onde você vem. Clique em `Ableton Live ou Bitwig`: o layout de lançamento de clipes abre. Depois, `Exibir › Estilo de layout › Layout de lançamento de clipes` troca para ele a qualquer momento.
2. **Preencha um slot.** Arraste um sample ou um pattern do Browser para um slot, ou clique com o botão direito num slot vazio e escolha `Colocar um pattern aqui`.
3. **Dispare.** Clique no triângulo à esquerda de um clipe, ou no triângulo de uma cena na coluna `Cenas` para disparar a linha toda. Ou abra um dos seus sets `.als` (abaixo).

O que é diferente do Live:

- A Playlist é o arranjo, e as faixas dela são as colunas da grade. Uma faixa que disparou um clipe fica na grade até você apertar `Voltar à Playlist`.
- Fora da grade, as teclas seguem o FL Studio. `Ctrl+Z` desfaz um passo e, pressionado de novo, refaz.
- Só alguns dos devices próprios do Live são convertidos (veja Bom saber). Plugins de terceiros vêm com o estado deles.
- O layout Pattern, o jeito de trabalhar do FL Studio com Channel Rack e patterns, funciona no mesmo projeto.

## Abrir um set do Live

1. Escolha `Arquivo › Abrir...` (`Ctrl+O`) e selecione o `.als`. Sets salvos pelo Live 11 e pelo Live 12 são lidos.
2. Escolha `Exibir › Estilo de layout › Layout de lançamento de clipes` para trabalhar com a grade de clipes, para onde vão os clipes de Session e as cenas do set.
3. Use a chave `Grid / Both / Song` na barra de título da Playlist para mostrar a grade, a Playlist ou as duas.
4. Escolha `Arquivo › Salvar`. Ele pergunta onde gravar um arquivo `.lynx`. O `.als` não é alterado.

`Exibir › Estilo de layout › Layout Pattern (padrão)` volta ao anterior. A mesma escolha está em `Opções › Configurações gerais...`. Patterns e o Channel Rack continuam disponíveis nos dois layouts.

## O que corresponde a quê

| No Live | No LYNX SHARE |
|---|---|
| Session view | A grade de clipes do layout de lançamento de clipes |
| Vista de arranjo | A Playlist |
| Faixas | Faixas da Playlist, que são as colunas da grade de clipes |
| Cenas | Cenas, as linhas da grade de clipes. Uma cena pode definir o andamento ao ser disparada |
| Quantização de disparo | `Global`, `Nenhum`, de 8 compassos até 1 compasso, ou um valor de nota de 1/2 a 1/32, por clipe se quiser |
| Modos de disparo | `Gatilho`, `Gate`, `Alternar` e `Repetições` |
| Follow actions | Action A e Action B, cada uma com uma chance |
| Botões de parada de clipe | Um slot vazio pode ter um botão de parada |
| Voltar ao arranjo | `Voltar à Playlist` |
| Modos de warp | `Beats`, `Tons`, `Textura`, `Re-Pitch`, `Complexo` e `Complex Pro` na visão de clipe do layout de lançamento de clipes; veja [Modos de stretch e warp](/wiki/stretch-and-warp-modes/) |
| Simpler, Sampler e drum racks | Samplers do LYNX SHARE |
| Set `.als` | Arquivo de projeto `.lynx` |

## A grade de clipes

Um slot guarda um clipe de pattern ou um clipe de áudio.

- Uma faixa toca um clipe por vez. Um clipe disparado substitui o que estava tocando.
- Um disparo espera o próximo passo da quantização de disparo.
- `Legato` inicia o novo clipe na posição a que o clipe substituído tinha chegado. `Loop` é por clipe.
- Cenas podem ser inseridas, excluídas e renomeadas.
- Uma faixa que disparou um clipe fica em silêncio na Playlist até você pressionar `Voltar à Playlist`. Uma opção devolve as faixas quando o transporte para.

As follow actions rodam depois de um número de compassos ou de passagens do clipe. As ações são `Nenhuma ação`, `Parar`, `Tocar de novo`, `Anterior`, `Próx.`, `Primeiro`, `Último`, `Qualquer` e `Outros`. Uma chave liga ou desliga as follow actions para a grade inteira.

Selecione vários clipes e escolha `Criar cadeia de ações seguintes` no menu deles (`Ctrl+Shift+Enter`), como no Live: cada clipe toca uma vez e segue para o próximo, e o último volta ao primeiro. O áudio solto na grade ou na Playlist do layout de lançamento de clipes é ajustado ao andamento do projeto (`Áudio solto no layout Clip-launch segue o tempo` nos extras do LYNX).

## O que é importado de um .als

- Faixas MIDI, de áudio, de grupo e de retorno, andamento, fórmula de compasso, locators, o loop, configurações do mixer (volume, pan, mute, solo, sends) e a automação delas.
- Plugins VST2 e VST3 com o estado deles, se o mesmo plugin estiver instalado. Veja [Plugins de terceiros](/wiki/plugins/).
- Clipes de Session e cenas, na grade de clipes, com o modo de disparo, a quantização, o legato, o loop, as follow actions e os botões de parada. Para colocá-los na Playlist, uma seção por cena, mude `Clipes de sessão de sets do Live` em `Opções › Configurações gerais...`.
- Envelopes de clipes MIDI (a automação de clipes do Live), como faixas de eventos do pattern do clipe. Os envelopes de dispositivos que não são convertidos são listados no relatório.
- As notas fora das bordas de um clipe. Um clipe que toca uma vez só as mantém, então elas voltam quando você move as bordas e quando o set é exportado de novo.
- Marcadores de warp.

## Exportar um .als

1. Escolha `Arquivo › Exportar › Set do Ableton Live (.als)...`.
2. Em `Salvar para`, escolha `Live 12` ou `Live 11 (também abre no Live 12)`.
3. Em `Amostras`, copie-os para a pasta de projeto do set ou aponte para onde estão.
4. Escolha uma pasta. O set é salvo como `<name> Project/<name>.als`.

| Gravado | Não gravado |
|---|---|
| Uma faixa MIDI por canal, com as notas como clipes MIDI | Os instrumentos e efeitos próprios do LYNX SHARE, exceto o Helix, que vira Wavetable. As faixas e as notas deles são mantidas |
| Faixas de áudio com stretch, transposição, ganho, fades e modo de warp | Automação de parâmetros de efeitos |
| Grupos, retornos e sends | Rotas de insert para insert |
| Plugins VST2 e VST3 com o estado deles | |
| Marcadores e automação de volume, pan e andamento | |
| Envelopes de clipes MIDI do volume, do pan e dos envios da faixa | |
| A grade de clipes como clipes de Session e cenas, racks e Drum Racks | |

Um relatório depois da exportação lista o que ficou de fora.

## Os devices do Live e no que eles se transformam

Quando você abre um set `.als`, cada device do Live é procurado nesta tabela. As configurações e a automação do device passam quando a tabela diz isso; o relatório de importação lista o que ficou de fora.

| Device do Live | Vira no LYNX SHARE |
|---|---|
| Simpler, Sampler | Um canal Sampler, com suas zonas, envelopes, filtro e loop |
| Drum Rack, Instrument Rack, Audio Effect Rack | O Drum Rack, o Instrument Rack e o Audio Effect Rack, com cadeias e macros |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | O Synth integrado |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3 bandas) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay, Echo | Echoform |
| Grain Delay | Echoform no modo Pitch |
| Reverb | Atrium |
| Hybrid Reverb | Um Audio Effect Rack montado com Atrium (Halo para o Shimmer), Fruity Convolver, Facet EQ e Utility |
| Compressor | Crest Compressor (Sentry Gate no modo Expand) |
| Glue Compressor | Crest Compressor, estilo Bus |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (aproximado) |
| Cabinet | Facet EQ (aproximado) |
| Pedal, Dynamic Tube | Ember Saturator (aproximado) |
| Drum Buss | Anvil Bus |
| Roar | Um Audio Effect Rack montado com Ember Saturator ou Lo-fi, Filter, Facet EQ, Crest Compressor e Utility |
| Auto Filter, Auto Filter Legacy | Filter, com um Peak Controller para o LFO ou o seguidor de envelope |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (aproximado) |
| Auto Pan Legacy | Auto-pan, quando usado como panner |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger ou Orbit (Doubler), conforme o modo |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | Um Edison vazio, ou um Utility mudo |
| Arpeggiator | O arpejador do canal |
| Chord, Pitch, Velocity, Note Length | Gravados nas notas dos clipes |
| MIDI Effect Rack | Seus devices como na faixa, ou gravados nas notas |
| Plugins VST, VST3 e AU | O mesmo plugin, com o estado salvo |

Estes devices do Live ainda não têm equivalente. Eles são descartados, e o relatório de importação os lista: Analog, Electric, Tension, Collision, Impulse, Drum Sampler, External Instrument, Beat Repeat, Vocoder, Auto Shift, Shifter, Resonators, Redux Legacy, Filter Delay, Tuner, External Audio Effect, os antigos Phaser, Flanger e Frequency Shifter, os efeitos MIDI Scale, Random e CC Control e os devices Max for Live. Um instrumento descartado deixa a faixa com o Synth integrado, para que as notas ainda toquem.

## Bom saber

- Muitos dos devices do próprio Live entram como os do LYNX SHARE, com suas configurações e automação: EQ Eight, EQ Three, Channel EQ, Compressor, Glue Compressor, Multiband Dynamics, Limiter, Gate, Utility, Reverb, Hybrid Reverb, Delay, Echo, Grain Delay, Auto Filter, Saturator, Overdrive, Roar, Erosion, Vinyl Distortion, Corpus, Chorus-Ensemble, Redux, Auto Pan, Drum Buss, Spectral Time, Spectral Resonator, Looper, Simpler, Sampler, Drift, Operator, Wavetable e Meld, e, de forma aproximada, Amp, Cabinet, Pedal, Dynamic Tube, Auto Pan-Tremolo e Phaser-Flanger. Os outros são descartados e listados no relatório de importação.
- Os Instrument Racks e Audio Effect Racks entram com suas cadeias, zonas e macros, e um Drum Rack vira o Drum Rack do LYNX SHARE. O Arpeggiator do Live vira o arpejador do canal. Pitch, Velocity, Chord, Note Length e os MIDI Effect Racks são gravados nas notas.
- O relatório de importação lista o que ficou de fora.
- No Device View, um rack mostra os devices de suas cadeias na própria linha, e o modo Macro Map (os botões `Map` do rack) entrega o parâmetro de um device a uma macro, como no Live.
- O mixer Session tem o interruptor Solo / Cue do Live, com um `Cue Out` para os seus fones e um `Volume do cue`.
- O Live corta os clipes de áudio que se sobrepõem em um set exportado.
- Os warp markers de um set do Live são mantidos na importação e gravados de volta na exportação.

## Veja também

- [Playlist](/wiki/playlist/)
- [Layouts](/wiki/layouts/)
- [Importar projetos](/wiki/importing-projects/)
- [Formatos de arquivo](/wiki/file-formats/)
- [Dois fluxos de trabalho em um só programa](/why/#workflows)
- [Aprenda: tutoriais](/learn/)
