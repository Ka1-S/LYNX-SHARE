---
source: 70af28b5b5
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
O Editor de áudio mostra um trecho de áudio como forma de onda ou espectrograma. Seus recursos seguem o Edison do FL Studio. Você seleciona uma parte, edita e envia o resultado para a [Playlist](/wiki/playlist/) ou para um canal Sampler. Suas edições ficam no editor até você enviá-las ou salvá-las.

## Abrir

| Onde | O que abre |
|---|---|
| `Exibir › Editor de áudio` | O sample do canal Sampler selecionado, ou um editor vazio quando nenhum canal de sample está selecionado. Não tem tecla padrão; defina uma no gerenciador de [Atalhos](/wiki/shortcuts/) (`Abrir o editor de áudio`) |
| `Editar › Editor de áudio...` | Um editor vazio, para gravar nele ou abrir um arquivo |
| Channel rack, botão direito no nome de um canal Sampler › `Editar o sample no editor de áudio...` | O sample desse canal |
| Página do Sampler, botão direito na forma de onda › `Editar no editor de áudio` | O sample desse canal. Veja [Configurações do canal](/wiki/channel-settings/) |
| Playlist, menu de um clipe de áudio › `Editar sample` | O sample do clipe |
| Browser, menu de um sample › `Editar no editor de áudio...` | Esse arquivo |
| Mixer, menu de um insert › `Editor de áudio (gravar este insert)...` | Um editor pronto para gravar esse insert |
| Menu do botão de gravação › `Gravar no editor de áudio...` | Um editor vazio |

No layout Clip-launch, o botão `Editar` na Clip View de um clipe de áudio abre o sample na janela do editor.

## Selecionar

1. Arraste sobre a forma de onda para selecionar uma parte.
2. `Shift`+clique move a borda mais próxima da seleção para o ponto do clique.
3. `Ctrl`+clique coloca o cursor sem fazer seleção.
4. Clique duas vezes para selecionar a região sob o mouse. Sem região ali, seleciona o trecho entre os marcadores ao redor, ou tudo.
5. `Ctrl+A` seleciona tudo. `Esc` remove a seleção.

As ferramentas atuam na seleção, ou no áudio inteiro quando nada está selecionado. `Recortar`, `Delete`, `Aparar` e `Silêncio` precisam de uma seleção.

A roda dá zoom em torno do mouse e `Shift`+roda rola. `Exibir › A roda rola (LYNX)` inverte isso: a roda rola e `Ctrl`+roda dá zoom.

## O menu Editar

O botão de menu do editor tem `Arquivo`, `Formato`, `Editar`, `Selecionar`, `Ferramentas`, `Regiões`, `Exibir`, `Grade` e `Gravar`. Clique com o botão direito na forma de onda para ver a maioria dos itens de Edit.

| Item | O que faz |
|---|---|
| `Recortar`, `Copiar` | Recorta ou copia a seleção |
| `Colar inserindo` | Insere a área de transferência no cursor |
| `Colar substituindo` | Substitui a seleção pela área de transferência |
| `Colar mixando` | Mistura a área de transferência ao áudio |
| `Colar esticado` | Ajusta a área de transferência ao comprimento da seleção |
| `Delete` | Remove a seleção |
| `Limpar (silêncio)` | Deixa a seleção em silêncio |
| `Aparar (manter a seleção)` | Mantém só a seleção (`Ctrl+Del`, como no Edison) |
| `Inserir silêncio...` | Adiciona silêncio no cursor (`Ins`, como no Edison) |
| `Edição sem cliques (suave)` | Recorta, apaga, apara, cola e silencia sem cliques nas bordas |

O menu também tem `Colar mixando (envelope)`, `Colar mixando (espectral)...`, `Colar substituindo (bateria)`, `Enviar a seleção para um novo canal Sampler` e `Apagar a parte depois do loop`.

## Ferramentas e barra de ferramentas

O menu `Ferramentas` é agrupado em `Envelope`, `Amplitude`, `Forma de onda`, `Tempo`, `Canais`, `Síntese`, `Scripts`, `Gate de ruído`, `Espectral`, `Regiões` e `Análise`. Ele tem, entre outras, `Amplitude...`, `Normalizar`, `Fade in`, `Fade out`, `Curva do fade`, `Reverso`, `Esticar no tempo / mudar o tom...`, `Reamostrar...`, `Limpar (remover ruído)...`, `Equalizar...`, `Reverb por convolução...` e `Converter para MIDI`.

A barra de ferramentas tem botões para as edições comuns: `Recortar`, `Copiar`, `Colar`, `Delete`, `Aparar`, `Silêncio`, `Fade in`, `Fade out`, a curva de fade, `Normalizar`, `Amplitude...`, `Reverso`, `Inverter`, `Centro`, `Esticar...`, `Reamostrar...`, `Marcador`, `Região` e `Definir loop`.

Uma ferramenta com configurações abre a própria janela com `Restaurar`, `Pré-ouvir`, `Aceitar` e `Cancelar`. `Aceitar` vira um único passo de desfazer.

## Desfazer

O editor tem a própria lista de desfazer, separada da do projeto. `Ctrl+Z` desfaz e `Ctrl+Y` refaz os passos do editor. O botão `Histórico de desfazer` os lista.

Ao fechar um editor com edições não enviadas, ele pergunta antes: `Enviar ao canal` (ou `Salvar como...`), `Descartar` ou `Cancelar`.

## Enviar o resultado

O botão `Enviar` tem:

| Item | O que faz |
|---|---|
| `Enviar para a Playlist como clipe de áudio` | Coloca o áudio na Playlist |
| `Enviar para o canal selecionado` | Entrega o áudio ao canal Sampler selecionado |
| `Enviar para um novo canal Sampler` | Cria um novo canal com o áudio |
| `Enviar a seleção para um novo canal Sampler` | O mesmo, só com a seleção |
| `Replace the sample of "..."` | Devolve o áudio ao canal de onde veio |

`Arquivo › Salvar como WAV` salva em arquivo de 16 bits, 24 bits ou 32 bits float. O botão de arrastar leva a seleção, ou o áudio inteiro, para a Playlist ou para o Channel rack.

## Soltar um arquivo

Solte um arquivo de áudio do [Browser](/wiki/browser/) ou do seu sistema sobre o editor. Enquanto você o segura sobre a forma de onda, ela fica contornada e diz o que a soltura fará.

- Um editor vazio abre o arquivo.
- Sobre áudio, o arquivo o substitui. É um único passo de desfazer, então `Ctrl+Z` traz o áudio antigo de volta.
- Segure `Ctrl` ao soltar para inserir o arquivo no cursor.

## Teclas

Funcionam enquanto o editor está em foco.

| Tecla | O que faz |
|---|---|
| `Space` | Tocar ou parar |
| `R` | Gravar |
| `Del` | Apagar a seleção |
| `Ctrl+Del` | Trim: manter só a seleção |
| `Ins` | Inserir silêncio no cursor |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Recortar, copiar, colar |
| `Ctrl+Z` / `Ctrl+Y` | Desfazer, refazer |
| `Ctrl+S` | Salvar como WAV |
| `Home` / `End` | Cursor para o início ou o fim |
| `M` | Adicionar um marcador no cursor |
| `L` | Repetir a reprodução em loop |
| `S` | Forma de onda ou espectrograma |
| `E` | O que o mouse edita: a forma de onda ou um envelope |
| `C` | Liga ou desliga a edição sem cliques |
| `F` | Zoom para ver tudo |
| `+` / `-` | Aumentar ou diminuir o zoom |
| `1` a `5` | Modo de snap |
| `F2` | Propriedades do sample |

## Relacionados

- [Gravação](/wiki/recording/)
- [Configurações do canal](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Histórico de desfazer](/wiki/undo-history/)
