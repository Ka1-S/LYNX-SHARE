---
source: 0bccef2fdb
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Um canal `MIDI Out` não faz som por si. Ele envia MIDI para um teclado, módulo de som ou caixa de ritmos que você liga ao computador. O LYNX SHARE envia as notas no momento em que você as ouviria, então o equipamento fica no tempo do resto da música.

## Configurar

1. Conecte o sintetizador. Abra `Opções › Configurações de MIDI...` (`F10`). Em `Dispositivos de saída` o seu dispositivo deve aparecer. Se não aparecer, clique em `Atualizar lista de dispositivos`. A página diz `Nenhum dispositivo de saída MIDI encontrado.` quando nada está ligado.
2. Dê ao dispositivo um número de `Porta`, por exemplo 1. O número é só um nome que liga canais a dispositivos.
3. No [Channel Rack](/wiki/channel-rack/), clique na caixa `+ adicionar canal` e adicione `MIDI Out`. Ele está no menu de instrumentos, em `MIDI`.
4. Abra o canal. Defina o `Porta` com o mesmo número e escolha o canal MIDI que o seu sintetizador escuta (1 a 16).
5. Escreva as notas do canal no [Piano Roll](/wiki/piano-roll/), ou toque-as. O sintetizador as toca.

Uma porta pode ter vários dispositivos, e um dispositivo pode ser tocado por vários canais. Plugins cuja porta de entrada MIDI tem o mesmo número também tocam o canal.

## O que o canal envia

A janela mostra 72 controles em 8 páginas, 9 knobs por página.

| Item | O que faz |
|---|---|
| Notas | Note on e note off. `Mapear a cor da nota ao canal MIDI` envia cada nota no canal da sua cor |
| Patch e `Bank MSB / LSB` | Program change, com um bank select opcional antes |
| Controles | Cada knob envia um controlador (CC), RPN, NRPN, aftertouch de canal ou uma nota. Clique com o botão direito em um knob e escolha `Configurar...` para definir `Tipo`, `Controlador`, `Extensão` e `Canal substituto` |
| `Enviar pan, volume e pitch` | O pan, o volume e o tom do próprio canal saem como CC 10, CC 7 e pitch bend |
| `Restaurar` | Envia all controllers off (CC 121) e o resto do reset |
| `Enviar todos os valores dos controles agora` | No menu `Opções`. Envia de novo o valor de todos os controles ativos |

Os knobs se movem com clipes de automação e eventos de pattern, como qualquer outro knob. `Presets` carrega e salva um conjunto de controles como um preset `.fst` do FL Studio. Os seus presets ficam em `Meus presets`.

## Tempo

O LYNX SHARE calcula quando você ouviria cada nota: o início do bloco, mais o buffer, mais a latência de saída do dispositivo de áudio, mais o atraso dos plugins antes dela. Ele envia a mensagem nesse momento. Se o som do seu sintetizador também passa pelo dispositivo de áudio, os dois ficam juntos.

As notas seguradas quando você para a reprodução são encerradas, para que nada fique preso.

## O que ainda não funciona

- Mensagens SysEx não são enviadas a portas de hardware.
- No Linux, uma mensagem pode sair alguns milissegundos atrasada. É mais confiável com a prioridade de tempo real definida, como em [Configuração de áudio](/wiki/audio-setup/).
- Não há um instrumento combinado que envie MIDI a um sintetizador e traga o áudio dele de volta com compensação de atraso. Ligue o áudio do sintetizador a uma entrada e use-o em um insert do Mixer, ou use um [Hardware Insert](/wiki/hardware-outputs/).
- O caminho foi testado sem uma porta real, com um substituto. Relate se falhar com o seu dispositivo.

Para sincronizar também o clock do sintetizador, veja [Sincronizar com equipamento externo](/wiki/sync-with-hardware/).

## Veja também

- [Sincronizar com equipamento externo](/wiki/sync-with-hardware/)
- [Controladores MIDI](/wiki/midi-controllers/)
- [Channel Rack](/wiki/channel-rack/)
- [Enviar para equipamento externo](/wiki/hardware-outputs/)
