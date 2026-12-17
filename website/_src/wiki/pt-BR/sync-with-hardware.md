---
source: 133cd474e0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
A sincronização mantém duas máquinas no mesmo andamento e no mesmo ponto da música. O LYNX SHARE pode ser o líder (ele envia) ou o seguidor (ele recebe um clock). Os dois ficam na página MIDI: `Opções › Configurações de MIDI...` ou `F10`.

## Ser o líder: enviar sincronização

1. Em `Dispositivos de saída`, encontre o seu dispositivo. Clique em `Atualizar lista de dispositivos` se ele não aparecer.
2. Marque `Enviar sincronização mestre`.
3. Escolha o que enviar na caixa ao lado:

| Escolha | O que envia |
|---|---|
| `MIDI clock` | 24 pulsos por semínima, com Start, Continue, Stop e Song Position Pointer. O melhor para caixas de ritmo, sequenciadores e equipamento modular |
| `MTC 24 fps`, `MTC 25 fps` | MIDI Time Code na taxa de cinema ou PAL |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop-frame)` | MTC a 30 quadros por segundo |
| `MTC 29,97 fps (non-drop)`, `MTC 29,97 fps (drop-frame)` | MTC na taxa NTSC |

O MTC envia o tempo da música como quarter frames, mais um quadro completo quando a posição salta. Use-o com gravadores estilo fita e programas de vídeo. Use `MIDI clock` para qualquer coisa que trabalhe com andamento.

4. Aperte play. O outro dispositivo começa junto com o LYNX SHARE.

`Deslocamento (ms)` desloca a sincronização de -1000 a 1000 ms. Um valor positivo a envia mais tarde, um negativo mais cedo. Use quando o equipamento fica atrasado. Cada saída tem o próprio deslocamento.

`Enviar all notes off` envia uma mensagem de all notes off ao dispositivo quando o LYNX SHARE inicia e depois de uma exportação. Quando você salta para um ponto novo com `Reiniciar plugins no transporte` ligado, ele também envia all notes off em todos os canais MIDI (CC 123), para nenhuma nota ficar presa.

## Ser o seguidor: clock externo

Em `Sincronização externa`, escolha uma entrada em `Sincronizar com clock externo`. A entrada é ligada para você em `Dispositivos de entrada`.

O LYNX SHARE passa então a seguir o andamento, o Start, o Continue, o Stop e o Song Position Pointer do clock. Ele tira a média do andamento ao longo de alguns tempos para não saltar a cada pequena oscilação, e ignora mudanças abaixo de 0,1 BPM. Se ele se afasta da batida, volta com uma pequena mudança de velocidade. Uma diferença grande o faz saltar para o lugar certo.

`Deslocamento da sincronização externa (milissegundos)` toca o LYNX SHARE mais tarde com um valor positivo e mais cedo com um negativo. A linha abaixo mostra o estado: `Sem clock`, `Pronto, sem clock`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM` ou `Clock rápido demais!`.

## Bom saber

- O LYNX SHARE também segue o MIDI Time Code na mesma entrada quando não chega MIDI clock: começa na posição do timecode, toca no andamento do próprio projeto (o MTC não tem andamento), fica a no máximo dois quadros dele e para quando o timecode para. A linha abaixo mostra então `Seguindo o MIDI Time Code` e a posição.
- Um andamento definido pelo clock não redimensiona clipes de áudio. Defina o andamento final no projeto se precisar que o áudio combine.
- Você pode enviar sincronização e também tocar notas em um sintetizador externo. Veja [Tocar um sintetizador externo](/wiki/hardware-synth/).

## Veja também

- [Controladores MIDI](/wiki/midi-controllers/)
- [Tocar um sintetizador externo](/wiki/hardware-synth/)
- [Configuração de áudio](/wiki/audio-setup/)
