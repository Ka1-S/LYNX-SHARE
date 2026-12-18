---
source: 6da1c6e236
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![A página Audio da janela Settings, ainda sem dispositivo de saída escolhido](/assets/img/wiki/settings-audio.webp)

A página Audio da janela Settings define para onde vai o som e de onde vêm as gravações. Abra-a com `Opções › Configurações de áudio...`. O assistente de configuração (`Opções › Assistente de configuração (idioma, áudio, pastas de plugins)...`) também testa a saída de áudio.

## Colocar som para fora

1. Abra `Opções › Configurações de áudio...`.
2. Escolha um `Driver`. A nota embaixo da caixa diz para que serve esse driver.
3. Escolha um `Dispositivo de saída`.
4. Clique em `Tocar um som de teste`.
5. Leia a seção `Estado`. Ela mostra o driver em uso, a taxa de amostragem e a latência de saída, ou `Nenhum dispositivo de áudio aberto: escolha um dispositivo de saída.`

## Drivers

A caixa `Driver` lista os tipos de driver do seu sistema.

| Sistema | Driver | O que faz |
|---|---|---|
| Windows | Windows Audio (shared) | Os outros programas mantêm o som. O Windows mistura todos os programas em passos fixos, então o buffer não pode ficar abaixo desse passo |
| Windows | Windows Audio (shared, low-latency period) | Compartilhado, mas pede ao Windows um período de mixagem menor. Só alguns drivers aceitam |
| Windows | Windows Audio (exclusive, lowest latency) | O LYNX SHARE usa o dispositivo sozinho. Os outros programas ficam mudos enquanto ele toca |
| Windows | DirectSound (legacy) | Caminho de áudio antigo do Windows, com latência alta. Para quando os outros falham |
| Windows | ASIO | Drivers de baixa latência. O driver ASIO do fabricante funciona com o dispositivo dele |
| Windows | LYNX ASIO (built in) | O driver ASIO próprio do LYNX SHARE, para qualquer dispositivo, em reprodução e gravação. `Configurações do driver...` escolhe o modo compartilhado ou exclusivo e os dispositivos |
| macOS | Core Audio | O áudio do próprio sistema, compartilhado com os outros programas |
| Linux | PipeWire (native) | O LYNX SHARE fala direto com o PipeWire. `System default` segue a saída escolhida nas configurações de som do sistema |
| Linux | JACK / PipeWire | Para um servidor JACK em execução, ou PipeWire com `pipewire-jack` |
| Linux | ALSA | Fala com a placa de som. `default` ou `pipewire` compartilham o dispositivo; um dispositivo `hw:` toma a placa só para o LYNX SHARE |

No Linux, a primeira inicialização abre o primeiro entre PipeWire, JACK e ALSA que tiver dispositivos. A escolha salva é mantida.

`JACK / PipeWire` precisa de um servidor JACK em execução (jackd ou jackdbus), ou de PipeWire com `pipewire-jack`. Escolha `ALSA` e um dispositivo `hw:` para a menor latência direto na placa de som. O guia do Linux, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), tem os detalhes: a configuração de prioridade de tempo real, a nota sobre o Flatpak (ele não tem cliente JACK independente) e como o LYNX SHARE aparece nas ferramentas do PipeWire.

## As opções da página

| Opção | O que faz |
|---|---|
| `Driver` | O tipo de driver, da tabela acima |
| `Dispositivo de saída` | Onde o Master toca |
| `Dispositivo de entrada` | A fonte da gravação de áudio e das entradas dos inserts do Mixer. `(nenhum)` por padrão |
| `Taxa` | As taxas que o dispositivo oferece |
| `Tamanho do buffer` | Os tamanhos que o dispositivo oferece, cada um com a latência em milissegundos. Buffers menores respondem mais rápido quando você toca. Os maiores dão mais folga à CPU, com menos estalos |
| `Configurações do driver...` | Abre a janela própria do driver (drivers ASIO) |
| `Tocar um som de teste` | Toca um som de teste pelo dispositivo de saída |
| `Gravar áudio da entrada` | Grava os dois primeiros canais de entrada em um novo insert quando nenhum insert está armado |
| `Formato do arquivo` | As gravações são WAV de 24 bits ou WAV de 32 bits float, na taxa de amostragem do dispositivo |
| `Medir a ida e volta` | Toca 8 cliques de `Saída do ping` para `Entrada do ping` por um cabo ou loopback e mede o atraso, para que os takes caiam onde você tocou. Quando os cliques voltam baixos demais (uma saída de fone quase no mínimo, por exemplo), segue um ruído baixo por 3 segundos e o atraso é calculado a partir dele |
| `Medir de novo sempre que o dispositivo abrir` | Para um loopback que fica conectado: a ida e volta pode mudar um pouco cada vez que um driver inicia, então a medição roda de novo um segundo depois que o dispositivo abre. Desligado por padrão, porque toca os cliques na saída do ping |
| `Ajuste fino (amostras)` | Desloca todo take novo. Positivo é mais cedo na Playlist |
| `Faixa do metrônomo` | A faixa do Mixer por onde o metrônomo toca. `---` é o Master. O clique nunca entra numa exportação |
| `Tocar notas truncadas no transporte` | Toca as notas que cruzam a posição inicial |
| `Reiniciar plugins no transporte` | Limpa as caudas dos efeitos quando a reprodução começa ou salta |

## Render ahead

`Renderizar adiantado (menos CPU com buffers pequenos)` vem ligado por padrão. Fica na seção `CPU` da página Audio, junto com `Desativação inteligente` e as opções multithread. É um extra do LYNX SHARE, não uma configuração do FL Studio.

Um buffer pequeno é bom para tocar, mas deixa o computador com muito pouco tempo para cada pedaço de som. Um projeto pesado pode então estalar, mesmo com a carga média baixa. O render ahead dá mais folga às partes lentas.

Com ele ligado, as partes do projeto que ninguém toca ao vivo são renderizadas um pouco antes, em outra thread, e colocadas em uma fila de espera. O callback de áudio, o código que o dispositivo de som chama, só precisa então tocar a parte ao vivo e misturar o que já está pronto. O som é idêntico, bit a bit, ao de quando ele está desligado. Só muda o momento em que o trabalho é feito.

Algumas coisas ficam sempre em tempo real, para você ouvi-las na hora:

- inserts com entrada de áudio, saída de hardware ou hardware insert, e inserts que estão gravando
- os canais que você está tocando: os canais selecionados, as notas de um teclado MIDI, tudo o que você acabou de tocar
- o Master e tudo o que as partes ao vivo alimentam, como os sends
- o metrônomo e as janelas de plugin que mostram medidores ao vivo

Quanto ao resto, uma mudança feita durante a reprodução é ouvida um pouco atrasada: um movimento de knob, um movimento de fader, uma nota que você edita em um pattern ou a janela própria de um plugin. No máximo cerca de 25 ms. Enquanto você continua girando um knob, o atraso diminui para cerca de um buffer, e volta a crescer um quarto de segundo depois que você para.

Parar ou saltar pela música descarta o que foi renderizado antes. As exportações offline nunca usam o render ahead.

Desligue-o se precisar ouvir uma edição no mesmo instante com um buffer grande, ou se quiser testar algo contra o caminho simples em tempo real. Se o seu projeto já roda bem no seu tamanho de buffer, você não verá diferença.

Ainda não há na tela uma marca que mostre quando o render ahead está funcionando.

## Quando não há som

- Olhe primeiro o `Estado`. Se nenhum dispositivo estiver aberto, escolha um dispositivo de saída.
- Teste outro driver. No Windows, `Windows Audio (compartilhado)` deixa os outros programas com som, e `DirectSound (antigo)` existe para quando os outros falham.
- Confira o fader do Master no [Mixer](/wiki/mixer/) e o knob `MASTER` na barra de ferramentas.
- No modo Pattern só toca o pattern atual. Se ele estiver vazio, você não ouve nada. Aperte `L` para o modo Song.
- No Linux, se o som falhar, o `Estado` mostra se a thread de áudio recebeu prioridade de tempo real. A página [Solução de problemas](/wiki/troubleshooting/) tem a correção.

## Se o dispositivo de áudio parar

Uma interface de áudio pode sumir no meio de uma sessão: um cabo USB sai, um driver reinicia ou o sistema remove o dispositivo. O LYNX SHARE fica de olho nisso e não deixa você no escuro.

O que acontece:

1. O LYNX SHARE mostra um aviso, `The audio device {name} stopped`, com o nome do dispositivo.
2. Se você estava gravando, a gravação para e o take é mantido. O aviso diz isso: `Recording stopped and the take is kept.` O que chegou ao arquivo antes de o dispositivo sumir está no take.
3. O sistema pode passar para a saída padrão nesse meio tempo. O LYNX SHARE não trata isso como uma escolha sua.
4. Quando o dispositivo aparece de novo na lista, o LYNX SHARE o reabre com o driver, a taxa de amostragem e o tamanho de buffer que ele tinha. Tenta mais ou menos a cada 2 segundos e desiste depois de cerca de 20 segundos. Um segundo aviso diz `{name} is back: LYNX SHARE uses it again`.

Se você escolher outro dispositivo em `Opções › Configurações de áudio...` enquanto o primeiro está ausente, essa escolha permanece. O LYNX SHARE não volta por conta própria.

Se ele não reabrir sozinho:

- Verifique se o dispositivo aparece em `Dispositivo de saída`. Escolha-o de novo e clique em `Tocar um som de teste`.
- Teste o cabo e outra porta USB e depois `Atualizar lista de dispositivos` na página MIDI, para equipamentos MIDI.
- Com um driver que precisa de reinício (depois de uma atualização, por exemplo), escolha o dispositivo de novo após reiniciar o driver ou o computador.

Os dispositivos MIDI seguem a mesma ideia. Um teclado que você conecta depois aparece na lista `Dispositivos de entrada` sem reiniciar.

Se o LYNX SHARE terminar enquanto abre um dispositivo, por exemplo porque o driver trava, o início seguinte registra isso depois da mensagem sobre o encerramento inesperado: `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Escolha o dispositivo de novo em `Opções › Configurações de áudio...` quando o driver dele funcionar. [Solução de problemas](/wiki/troubleshooting/) tem mais.

## Bom saber

- O ASIO existe só no Windows.
- Com `Windows Audio (compartilhado)`, o menor buffer é o passo de mixagem do sistema. A nota embaixo da caixa `Driver` dá o valor para o seu dispositivo. Para menos latência, use o modo exclusivo ou um driver ASIO.
- Com o PipeWire, o buffer vai de 32 a 2048 amostras e a taxa de amostragem de 44,1 a 192 kHz. Se o PipeWire mantiver a taxa dele, ele reamostra o fluxo do LYNX SHARE.
- Com o PipeWire, quando um dispositivo nomeado é desconectado, o LYNX SHARE volta para `System default` e mantém o tamanho do buffer.
- Se o PipeWire abre o dispositivo mas nunca pede áudio ao LYNX SHARE, uma mensagem avisa depois de um segundo e meio. Isso acontece quando nenhum gerenciador de sessão (WirePlumber) está rodando para conectar os fluxos. Inicie-o, por exemplo com `systemctl --user start wireplumber`, ou escolha ALSA.
- O `Estado` também mostra a carga de CPU do áudio e conta as falhas (buffer underruns). Com uma entrada aberta, mostra a latência de entrada e a ida e volta: a medida, quando `Medir a ida e volta` tem um resultado para esta configuração, senão os números do driver.
- Os drivers muitas vezes informam menos atraso do que realmente existe. O ASIO4ALL com uma interface USB deixa de fora cerca de 4 ms, e o `Windows Audio (compartilhado)` pode deixar de fora muito mais. Sem uma medição, os takes então caem esse tanto atrasados. Meça a ida e volta uma vez por driver, dispositivo, taxa de amostragem e tamanho de buffer, com um cabo ou loopback de uma saída para uma entrada. Sem loopback nada consegue medi-la, e são usados os números do driver.
- O ASIO4ALL guarda a escolha de dispositivos para cada programa. Se o LYNX SHARE ficar mudo com o ASIO4ALL, clique em `Configurações do driver...` e ligue sua interface lá.
- No Mac, para gravar de um dispositivo e ouvir por outro (por exemplo, um microfone USB e os alto-falantes embutidos), junte os dois em um só no Configuração de Áudio e MIDI: "+" › "Criar Dispositivo Agregado", marque os dois dispositivos e ligue "Correção de Desvio" no que não é a fonte de clock. Depois escolha o dispositivo agregado como `Dispositivo de saída` e `Dispositivo de entrada`. Dois dispositivos separados mantêm cada um o seu próprio clock e, numa tomada longa, eles se desencontram, o que pode dar estalos.
- Fones e caixas Bluetooth adicionam um atraso próprio, muitas vezes de 100 a 300 ms, que o driver não informa, e muitos headsets passam para um modo de baixa qualidade enquanto o microfone deles está aberto. Grave e toque ao vivo com fones com fio ou com a saída da sua interface; Bluetooth serve para ouvir depois.
- Você pode listar os drivers e dispositivos sem abrir a janela. Veja `--devices` em [Linha de comando](/wiki/command-line/).

## Vindo do FL Studio: as opções de buffer dele

As configurações de áudio do FL Studio têm quatro chaves de buffer. O LYNX SHARE não tem nenhuma delas, por estes motivos:

| FL Studio | No LYNX SHARE |
|---|---|
| `Mix in buffer switch` (ASIO) | Sempre ligado: o LYNX SHARE mixa dentro da troca de buffer do driver |
| `Triple buffer` (ASIO) | Use `Renderizar adiantado (menos CPU com buffers pequenos)` (ligado por padrão) ou um buffer maior. Os dois evitam estalos perto do limite da CPU |
| `Use hardware buffer` (Primary Sound Driver) | O Windows não mixa DirectSound em hardware desde o Vista |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` e ASIO já rodam em 32 bits float. `DirectSound (antigo)` continua em 16 bits |

## Veja também

- [Configurações](/wiki/settings/)
- [Gravação](/wiki/recording/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Solução de problemas](/wiki/troubleshooting/)
- [Dicas de desempenho](/wiki/performance-tips/)
- [Enviar para equipamento externo](/wiki/hardware-outputs/)
