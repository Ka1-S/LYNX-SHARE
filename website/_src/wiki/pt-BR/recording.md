---
source: 8bdc0bcf95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![A janela Recording pergunta o que gravar: áudio, notas e automação, tudo, ou áudio no editor de áudio](/assets/img/wiki/record-dialog.webp)

O botão de gravar no transporte, ou a tecla `R`, liga a gravação. Na primeira vez, uma janela pergunta o que você quer gravar. O áudio vai para a [Playlist](/wiki/playlist/) como clipes de áudio. As notas vão para o pattern atual. Os controles que você mexer viram automação.

## Gravar um microfone ou um instrumento

1. Abra `Opções › Configurações de áudio...` e escolha um dispositivo de entrada.
2. Abra o [Mixer](/wiki/mixer/) (`F9`) e selecione um insert vazio.
3. Clique na caixa de entrada acima dos slots de efeito do insert e escolha uma entrada. Os pares estéreo vêm primeiro; os canais únicos são marcados com `(mono)`.
4. Clique no botão de armar gravação ao lado da caixa de entrada, ou no ponto da fileira de ícones sob a faixa do insert.
5. Aperte `R` e escolha `Áudio, na Playlist como clipe de áudio`.
6. Aperte play se a reprodução não começou sozinha e toque.
7. Aperte stop. O take é um clipe de áudio na Playlist.

`Shift+R` faz os passos 4 a 6 com uma só tecla: arma o insert selecionado, grava só áudio e inicia a reprodução. Aperte de novo para parar.

Um insert armado não precisa de entrada. Sem ela, ele grava o áudio roteado para ele (samples, instrumentos, outros inserts) na posição escolhida no menu da caixa de entrada, `Pós-EQ` por padrão, então você pode fazer o bounce de um insert para um clipe enquanto ouve. Com uma entrada também, o take guarda a entrada e o áudio roteado juntos, como no FL Studio.

Quando você escolhe uma entrada para um insert que grava mais do que essa entrada (outros canais que enviam para ele também são gravados), o LYNX SHARE pergunta, como o FL Studio faz, se deve trocar para `Só a entrada externa`. Responda `Sim` para gravar só a entrada nesse insert.

## Gravação de áudio com um clique

`Ferramentas › Gravação de áudio com um clique` inicia um take em um passo, como no FL Studio. Ele atua no insert do mixer selecionado. Com o Master ou nada selecionado, usa o primeiro insert com uma entrada ou, se não houver, um insert livre.

| Comando | O que faz |
|---|---|
| `No editor/gravador de áudio Edison` | Põe o Edison no insert, configurado para gravar quando a reprodução começa, e inicia a reprodução. Veja [Mixer](/wiki/mixer/) |
| `Na playlist como clipe de áudio` | Troca para o modo Song, arma o insert, pede a entrada dele se não tiver nenhuma, e inicia a gravação e a reprodução. Inserts que já estão armados gravam como estão |

## O que a janela Recording oferece

| Escolha | O que faz |
|---|---|
| `Áudio, na Playlist como clipe de áudio` | Arma o insert do mixer selecionado e pede a entrada dele se não tiver nenhuma |
| `Notas e automação` | Grava notas de um teclado MIDI ou do teclado do computador, e os controles que você mexer |
| `Tudo` | Notas, automação e áudio dos inserts armados |
| `Áudio, no editor de áudio` | Grava a entrada em um novo editor de áudio enquanto a música toca |

Marque `Não perguntar de novo` para manter a sua escolha. Depois disso, clique com o botão direito no botão de gravar para ver o filtro de gravação: `Automação`, `Notas`, `Áudio`, `Clipes` e `Perguntar o que gravar ao iniciar a gravação` para trazer a janela de volta.

## A caixa de entrada de um insert

![O Mixer com o insert 3 armado e a caixa de entrada nas entradas 1 e 2](/assets/img/wiki/mixer-input.webp)

| Opção | O que faz |
|---|---|
| `Fonte de entrada de áudio` | A entrada do dispositivo que este insert toca e grava, ou `(nenhum)` |
| `Gravar` | Onde o take é captado: `Só a entrada externa`, `Entrada externa e do mixer`, `Pós-efeitos`, `Pós-EQ`, `Pós-volume e pan` ou `Pós-faixa` |
| `Gravar também a entrada seca como segundo take (LYNX)` | Guarda a entrada sem processamento ao lado de um take processado |
| `Monitorar entrada externa` | `Desligado`, `Quando armado`, `Auto (quando armado, não durante a reprodução)` ou `Ligado` |
| `Protegido contra gravação (não pode ser armado)` | Protege o insert de ser armado por engano |

## Gravar notas

As notas vêm de um teclado MIDI, do teclado do computador (`Ctrl+T`) ou do teclado na tela, e vão para os canais selecionados no pattern atual. Veja [Controladores MIDI](/wiki/midi-controllers/).

- `Mesclar notas gravadas` (`Ctrl+B`) decide entre overdub e substituição. Ligado, as notas novas se juntam às notas do pattern. Desligado, as notas antigas de um canal gravado são apagadas.
- `Quantizar as notas gravadas no snap global` está nas opções de gravação.
- `Edição por passos` (`Ctrl+E`) funciona com a música parada: cada nota que você toca entra no pattern, um passo da grade depois do outro. Como no FL Studio, `Numpad *` pula um passo (uma pausa) e `Numpad /` volta um. Segure uma nota e aperte `Numpad *` para deixá-la um passo mais longa a cada vez. O pedal de sustain também pula um passo. Veja [Step edit](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `Capturar MIDI` (`Ctrl+Shift+Alt+R`) põe no pattern as notas que você acabou de tocar, mesmo com a gravação desligada. Veja [Capturar o que você acabou de tocar](#capture-what-you-just-played).
- O pedal de sustain (CC 64) e o pedal de sostenuto (CC 66) seguram as notas que você toca, e uma nota gravada dura até o pedal subir. Um canal Layer repassa o pedal para os canais dele. Com `O pedal controla o fim das notas` desligado em `Opções › Configurações de MIDI...`, o pedal vai para os plugins como um controlador.
- No modo Song, as notas gravadas em um clipe de pattern mais longo que o pattern ficam onde você as tocou, e o pattern cresce. O take não é dobrado de volta sobre os primeiros compassos do pattern. Com `Clipes de pattern esticados repetem o pattern (LYNX)` ligado, só as notas tocadas sobre compassos que já tinham notas entram no loop.

Os controles que você mexe durante a gravação são escritos como clipes de automação no modo Song e como eventos do pattern no modo Pattern. Veja [Automação](/wiki/automation/).

## Opções de gravação

As opções estão em `Opções › Gravação` e no menu de clique direito do botão de gravar.

| Comando | Tecla | O que faz |
|---|---|---|
| `Contagem` | `Ctrl+P` | Desligado, 1 compasso, 2 compassos ou 4 compassos de metrônomo antes de a gravação começar. `Ctrl+P` alterna entre desligado e a duração que você escolheu por último. A escolha é guardada quando você fecha o programa; uma instalação nova começa com 1 compasso, como o FL Studio |
| `Metrônomo` | `Ctrl+M` | Clique durante a reprodução |
| `Esperar a primeira nota para começar` | `Ctrl+I` | A gravação espera até você tocar |
| `Gravação em loop` | nenhuma | A gravação entra em loop em vez de seguir adiante |
| `Áudio: punch in/out na região de loop` | nenhuma | Toca pela região de loop e guarda só o áudio dentro dela |
| `Áudio: pre-roll` e `post-roll` | nenhuma | Desligado, 1, 2 ou 4 compassos tocados antes do punch-in e depois do punch-out |
| `Gravar inicia a reprodução` | nenhuma | Ligar a gravação também aperta play |
| `Desarmar os inserts quando a gravação parar` | nenhuma | Os inserts armados são liberados depois de cada take |

`Baixa latência durante a gravação` fica no menu do botão direito do botão de gravar e no menu do insert do Mixer, em `Gravação em disco`. Vem desligado por padrão. Enquanto um insert com entrada está armado, ou o monitoramento dele está em `Ligado`, os efeitos que acrescentam latência no caminho até o Master são ignorados. Isso muda só o que você ouve: um insert mantém todos os seus efeitos quando o take é captado depois deles, por exemplo com `Pós-efeitos`. Os efeitos voltam quando o insert é desarmado.

`Alinhar as gravações com a latência do áudio` (FL Studio: Latency compensation) está no mesmo menu `Gravação em disco` e vem ligado por padrão, como no FL Studio. Ele move cada take para trás pelo tempo de ida e volta do dispositivo de áudio, pelo valor `Ajuste fino (amostras)` das configurações de áudio e pela compensação de atraso dos plugins. Desligue para manter os takes onde foram gravados.

`Ferramentas › Cancelar gravação` descarta o que a passada de gravação atual escreveu (notas, automação e takes de áudio) e desliga a gravação. A reprodução continua e os inserts armados continuam armados.

## Gravação em slots de clipe

No [layout de lançamento de clipes](/wiki/layouts/), os takes podem ir para a grade de clipes em vez da Playlist, como no Ableton Live.

- Arme uma faixa com o botão de armar dela no mixer Session. Os slots vazios dela mostram então um botão redondo de gravar no lugar do quadrado de parar. Clique em um para gravar nesse slot.
- `Gravação de sessão`, sob a grade, grava as faixas armadas na cena selecionada. Enquanto os clipes delas tocam, notas novas são acrescentadas a eles (overdub).
- `Duração fixa de gravação`, no menu de um slot vazio, encerra uma gravação em um slot depois de 1 ou mais compassos, e o clipe continua tocando. `Desligado` grava até você parar.

## Gravação em loop e takes

Com `Gravação em loop` ligado, a gravação repete a região de loop no modo Song, ou o pattern no modo Pattern. Desligado, a gravação segue direto.

Cada passagem de uma gravação de áudio em loop cai na próxima faixa livre da Playlist, e as faixas formam um grupo. Duas chaves no menu `Gravação em disco` do Mixer decidem isso, as duas ligadas por padrão como no FL Studio: `Agrupar takes gravados em loop` põe as passagens seguintes no grupo da primeira, e `Nomear faixas da playlist automaticamente` dá a elas o nome e a cor da faixa da primeira passagem. Elas valem enquanto `Criar clipe de áudio automaticamente` está ligado. `Mesclar notas gravadas` decide o que toca depois que você para: desligado silencia todas as passagens, ligado toca todas. Clique com o botão direito em uma faixa do grupo e escolha `Fazer comp destas tomadas` para montar um único take com as passagens. `Após gravar em loop, só a última passagem toca`, nas opções de gravação, volta a uma só faixa.

## Clique e contagem

### O metrônomo

O botão do metrônomo na barra de ferramentas (ou `Ctrl+M`) dá um clique em cada tempo enquanto a música toca. O primeiro tempo de cada compasso soa dois semitons mais agudo.

Clique com o botão direito no botão para escolher o som: `Chimbal`, `Tique`, `Bipe`, `Cowbell` ou `Pulso`. Se o FL Studio estiver instalado, seus próprios samples de clique são usados; caso contrário, o LYNX SHARE toca sons de mesma duração e nível. O volume fica em `Opções › Volume do metrônomo`. O clique nunca faz parte de uma exportação ou de um bounce.

Para mandar o clique só para os fones, ou por outro insert, abra `Opções › Configurações de áudio...` e defina `Faixa do metrônomo` na seção Mixer. `---` é o Master.

No layout de lançamento de clipes, o mesmo menu também tem `Ativar só durante a gravação`.

Ainda não há acento por tempo nem subdivisões.

### A contagem

Uma contagem dá a você compassos de clique antes de a gravação começar, para sentir o andamento.

1. Clique no botão de contagem, ou clique nele com o botão direito, e escolha `1 compasso`, `2 compassos` ou `4 compassos` (ou `Desligado`). `Ctrl+P` alterna entre desligado e a última duração que você escolheu.
2. Aperte Record e depois Play.
3. O clique toca durante a contagem mesmo com o metrônomo desligado, e a gravação começa exatamente no próximo compasso. Uma contagem de 1 compasso a 120 BPM em 4/4 são quatro cliques e 2 segundos.

A duração da contagem é exata até a amostra, e o take é posicionado com exatidão, então o áudio gravado fica na grade.

### O ajuste da contagem: tocar um pouco adiantado

Muitas vezes você começa um instante cedo demais. Com o ajuste ligado, uma nota tocada logo antes do tempo um é movida para o tempo um, em vez de cair antes do início da música. As notas tocadas durante a contagem não são descartadas.

Clique com o botão direito no botão de gravar e abra `Notas tocadas logo antes do início vão para ele`:

| Opção | Uma nota até esta distância antes do início é movida para ele |
|---|---|
| `Desligado (manter o tempo real)` | nada é movido |
| `Fusa (1/32)` | uma nota de 1/32 |
| `Semicolcheia (1/16)` | uma nota de 1/16 (padrão) |
| `Colcheia (1/8)` | uma nota de 1/8 |
| `Semínima (1/4)` | uma semínima |

As notas mais cedo que isso mantêm o lugar real. No modo Song, uma nota tocada antes do início da música é descartada. No modo Pattern, uma nota mais cedo assume o lugar dela no loop do pattern, como se o pattern já tivesse tocado antes. Uma nota que você segura além do início termina no fim do loop. O ajuste vale só para notas, não para áudio.

## Ouvir a si mesmo ao gravar

Monitorar é ouvir a entrada (seu microfone ou guitarra) pelas caixas ou pelos fones enquanto você toca. Use fones, senão o microfone vai captar as caixas.

### Escolha quando ouvir

Cada insert do mixer tem uma configuração de monitor. Clique com o botão direito na caixa de entrada do insert no [Mixer](/wiki/mixer/) e veja em `Monitorar entrada externa`:

| Modo | Você ouve a entrada |
|---|---|
| `Desligado` | nunca |
| `Quando armado` | enquanto o insert está armado. É o padrão para inserts novos |
| `Auto (quando armado, não durante a reprodução)` | quando o insert está armado e você está gravando ou parado, mas não enquanto a música toca sem gravar |
| `Ligado` | sempre |

O comando `Monitoramento da entrada liga/desliga (trilha do mixer selecionada)` alterna o insert selecionado entre `Ligado` e o modo anterior dele. Não tem tecla por padrão; atribua uma em [Atalhos](/wiki/shortcuts/) ou execute-o pela paleta de comandos. Uma dica informa o novo modo. Projetos salvos antes de `Quando armado` virar o padrão mantêm a configuração `Automático`.

Se o Master tem uma entrada e um insert com os mesmos canais também tem, você ouviria a entrada duas vezes. O LYNX SHARE avisa quando você configura isso.

### Mantenha o atraso pequeno

O que você ouve é a entrada depois de passar pelos efeitos do insert. Efeitos que precisam de tempo para funcionar (alguns compressores, EQs de fase linear, plugins com look-ahead) acrescentam atraso. Cantar com esse atraso é difícil.

Ligue `Baixa latência durante a gravação (ignora efeitos que adicionam latência nos inserts armados ou monitorados)`. Ele fica no menu do botão direito do botão de gravar e no menu do insert do Mixer, em `Gravação em disco`. Vem desligado por padrão. Enquanto está ligado:

- Um insert armado, ou com o monitoramento em `Ligado`, pula os efeitos que acrescentam latência, então você ouve a sua entrada com quase nenhum atraso.
- Um efeito pulado mostra uma luz âmbar. Passe o mouse por cima e a dica diz quantos milissegundos ele acrescenta.
- Os efeitos voltam quando você desarma o insert.

Isso muda o que você ouve, não o que é gravado. Se o take é captado depois dos efeitos (por exemplo `Pós-efeitos`), o take ainda os tem.

Reduza também o tamanho do buffer em `Opções › Configurações de áudio...` até onde o seu computador aguentar; veja [Configuração de áudio](/wiki/audio-setup/). A chave de baixa latência do LYNX SHARE é uma chave global, não uma marca por faixa como no FL Studio.

## Punch e gravação em loop

### Punch in e out: corrigir uma frase

O punch permite substituir uma parte de um take sem mexer no resto. Toque a música inteira, e só o áudio dentro de uma região é mantido.

1. Defina a região de loop na [Playlist](/wiki/playlist/) sobre a parte a refazer.
2. No menu do botão direito do botão de gravar, ligue `Áudio: punch in/out na região de loop (toca através dela, guarda só a região)`. O botão de punch da barra de ferramentas faz o mesmo.
3. Opcional: defina `Áudio: pre-roll (toca antes do punch-in ou da posição de início)` e `Áudio: post-roll (toca depois do punch-out e para)` como Off, 1, 2 ou 4 compassos. O pre-roll deixa você ouvir a música antes de entrar.
4. Arme um insert e aperte Record e Play.

A música toca até a região. O clipe de áudio que você obtém é exatamente a região, nem uma amostra a mais, e a gravação para sozinha depois do post-roll.

Os pontos de punch são as pontas da região de loop; ainda não há marcadores de punch separados.

Punch e gravação em loop funcionam juntos: faça o punch da região de loop e ligue `Gravação em loop` para ter várias tentativas em uma frase; veja [Gravação em loop e takes](#loop-recording-and-takes). A chave `Contagem` também vale; veja [Clique e contagem](#click-and-count-in).

## Capturar o que você acabou de tocar

Você improvisa no teclado, toca algo ótimo e percebe que a gravação estava desligada. O `Capturar MIDI` traz isso de volta. O LYNX SHARE guarda as notas que você toca, então elas não se perdem.

Execute-o pela entrada `Capturar MIDI: as notas recém-tocadas sem gravar vão para o pattern` do menu do botão direito do botão de gravar, ou aperte `Ctrl+Shift+Alt+R`. Funciona com um teclado MIDI, com o teclado do computador e com o teclado na tela.

### Para onde vão as notas

| Layout | As notas vão para |
|---|---|
| Modo Pattern e Song | o pattern atual, onde você as tocou |
| [Layout de lançamento de clipes](/wiki/layouts/) com a grade de clipes à mostra | a faixa armada (ou a faixa selecionada da grade, se nenhuma estiver armada). Se essa faixa toca um clipe, as notas são acrescentadas a ele. Caso contrário, um novo clipe começa no slot da cena selecionada e é disparado na hora |

Uma dica diz quantas notas foram capturadas, ou `nothing to capture (play some notes first, without recording)`. Um só `Ctrl+Z` desfaz a captura inteira.

### Andamento na grade de clipes

Se o transporte está parado quando você captura na grade de clipes, o LYNX SHARE lê o andamento da frase que você tocou, como o Ableton Live faz. Ele precisa de pelo menos três notas; com menos, o andamento do projeto permanece. No modo Pattern e no modo Song o andamento nunca é alterado.

### Bom saber

- `Capturar automação` (no mesmo menu) faz o mesmo para os movimentos de knob e fader que você acabou de fazer: eles viram automação.

## Fazer o comp do melhor take

Fazer comp é montar uma boa performance a partir de vários takes. Cante uma estrofe quatro vezes e depois fique com a melhor linha de cada passagem. O LYNX SHARE faz isso com lanes de take, e o resultado é uma faixa de áudio comum.

### Colocar os takes em lanes

Grave com `Gravação em loop` ligado (veja [Gravação em loop e takes](#loop-recording-and-takes)). Cada passagem cai na própria faixa da Playlist, e as faixas formam um grupo. Clique com o botão direito em uma delas e escolha `Fazer comp destas tomadas`.

Uma nova faixa de comp aparece acima do grupo. Ela toca a última passagem, para começar. As faixas do grupo viram lanes de take, com nomes como `Vocal (take 1)`, `Vocal (take 2)`, e ficam silenciadas: só a faixa de comp toca. O comando fica cinza quando o grupo não tem áudio ou já tem um comp.

### Escolher trechos: duas maneiras

Use a que parecer melhor. As duas fazem a mesma coisa.

- **Deslizar.** Arraste pelo corpo de um clipe em uma lane de take, sobre a parte de que você gosta. O intervalo aparece enquanto você arrasta e vai para a faixa de comp quando você solta. Segure `Alt` para arrastar sem grade. As bordas do clipe e `Ctrl` mantêm as funções de sempre (redimensionar, copiar).
- **Selecionar e enviar.** Faça uma seleção de tempo na Playlist, clique com o botão direito na lane de take e escolha `Enviar a seleção de tempo ao comp`. O tempo selecionado vai para o comp, seja qual for o clipe de lane em que você clicar.

Deslizar sobre uma parte de uma lane em que esse take não tem clipe de áudio limpa o comp ali. Cada deslize é um passo de desfazer, então `Ctrl+Z` desfaz uma escolha ruim.

### Junções sem estalo

Onde o comp passa de um take para outro, os dois trechos se sobrepõem por 5 ms com um crossfade de potência igual (os dois ganhos seguem um seno e um cosseno), então não há estalo. Se um take não tem áudio depois da troca, o fade é encurtado para caber.

### Ouvir um take

Cada lane de take tem um pequeno botão de audição à esquerda da linha da faixa. Clique nele e essa lane toca no lugar do comp. Clique de novo para voltar. Só uma lane faz audição por vez, e nada é salvo por isso.

### Finalizar

Quando estiver satisfeito, clique com o botão direito em uma faixa do grupo e escolha `Consolidar comp (mantém o que toca, remove as trilhas de takes)`. A faixa de comp mantém os clipes e as lanes saem. Até lá você pode mudar de ideia.

Os trechos do comp são clipes de áudio comuns, então são salvos em `.lynx` e `.flp` como qualquer outro clipe. Gravar lanes de take de volta em `.als` ainda não foi feito, então um set exportado contém o comp apenas como clipes.

## Onde as gravações são salvas

- Um projeto salvo guarda os takes dele em `Audio/Recorded`, ao lado do arquivo do projeto.
- Um projeto não salvo grava em `LYNX/Recordings`, na sua pasta Música.
- Os takes são arquivos WAV na taxa de amostragem do dispositivo de áudio, em 16 bits, 24 bits ou 32 bits float. O formato (`Formato do arquivo`) e os nomes dos takes são definidos em `Gravação`, em `Opções › Configurações de áudio...`.
- `Abrir pasta de gravações` está no menu de clique direito do botão de gravar. `Arquivo › Excluir gravações não usadas e salvar...` remove os takes que o projeto não usa mais.

## Bom saber

- Um insert armado sem entrada não grava nada. O LYNX SHARE avisa e aponta para a caixa de entrada.
- A gravação se recusa a começar quando o disco tem menos de 30 segundos de espaço, e avisa abaixo de 10 minutos.
- `Opções › Gravar áudio da entrada` grava os dois primeiros canais de entrada em um novo insert quando nada está armado.
- No macOS, o sistema pede acesso ao microfone na primeira vez que você grava.
- Se o LYNX SHARE fechar durante a gravação, na próxima abertura ele oferece pôr os takes recuperados na Playlist.

## Veja também

- [Configuração de áudio](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Automação](/wiki/automation/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Solução de problemas](/wiki/troubleshooting/)
- [Tocar um sintetizador de hardware](/wiki/hardware-synth/)
- [Dicas de desempenho](/wiki/performance-tips/)
