---
source: 47827f9132
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
O MPE (MIDI Polyphonic Expression) permite que cada nota tenha o próprio bend, slide e pressão, como em um Seaboard, um Linnstrument ou um Push 3. É uma adição do LYNX SHARE: o FL Studio não tem chave de MPE. O LYNX SHARE mapeia o MPE nas propriedades de nota que o Piano Roll já tem.

## No que cada gesto se transforma

| No controlador | Mensagem MIDI | Propriedade da nota | Onde você vê |
|---|---|---|---|
| Deslizar o dedo para os lados ou dobrar a tecla | Pitch bend no canal próprio da nota | `Pitch fino`, em cents | A caixa de lane do Piano Roll: `Pitch fino` |
| Deslizar o dedo para cima e para baixo (slide, timbre) | CC 74 | `Mod X` | A caixa de lane: `Mod X` |
| Apertar mais forte depois do toque | Channel pressure | `Mod Y` | A caixa de lane: `Mod Y` |

As escalas:

- Pitch bend: a faixa de bend do canal membro é de 48 semitons, o padrão da especificação MPE. O fine pitch guarda de -120 a +120 cents, então um bend largo é cortado em 1,2 semitom.
- CC 74: o meio (64) é `Mod X` 0,5, o centro. Valores menores descem em direção a 0, os maiores sobem em direção a 1.
- Pressão: sem pressão é `Mod Y` 0,5, pressão total é 1. Um `Mod Y` abaixo de 0,5 não envia pressão.

## Ativar

1. Abra `Opções › Configurações de MIDI...` (`F10`).
2. Encontre o dispositivo. Na primeira lista, que mostra `Qualquer canal MIDI`, escolha `Controlador MPE` (no fim da lista).
3. Na caixa ao lado, escolha os canais membros, de `Canal 2` a `Channels 2-16`. A zona inferior do MPE usa o canal MIDI 1 como canal master e os canais de 2 em diante como uma nota cada.
4. Toque. Selecione um canal no [Channel Rack](/wiki/channel-rack/) com um instrumento que siga os valores.

O Sampler e o sintetizador integrado do LYNX SHARE seguem fine pitch, `Mod X` e `Mod Y`. Um plugin de terceiros recebe MPE quando `MPE` está ligado em `MIDI`, nas `Configurações do wrapper` da janela do plugin. Cada nota então sai no próprio canal MIDI, de 2 a 16, com o fine pitch como pitch bend desse canal, `Mod X` como CC 74 e `Mod Y` como pressão. Plugins que leem a afinação por nota do VST3 recebem a altura dessa forma.

## Gravar e editar

As notas gravadas guardam um valor de cada um dos três por nota. Elas aparecem como notas normais no [Piano Roll](/wiki/piano-roll/), e a caixa de lane as edita.

Na visão de clipe do layout de lançamento de clipes, a aba `MPE` mostra as curvas de cada nota. Sets do Live com expressão por nota abrem com as curvas. A aba tem lanes para `Slide`, `Pressão`, `Velocity` e `Velocity de soltura`, escolhidas no menu `Mostrar faixa:`. Em uma lane, clique na linha para adicionar um ponto, arraste um ponto para movê-lo e dê um clique duplo nele para apagá-lo. `B` é o Draw Mode: arraste para desenhar a curva. As curvas cobrem pitch bend, slide e pressão.

## Limites

- Só a zona inferior é compatível.
- O MPE vai apenas para fine pitch, `Mod X` e `Mod Y`. Não é um roteamento geral de modulação por voz.
- Não foi comparado com uma referência gravada de outro programa, nem testado com um controlador MPE real nos testes do próprio LYNX SHARE.

## Veja também

- [Controladores MIDI](/wiki/midi-controllers/)
- [Piano Roll](/wiki/piano-roll/)
- [Layouts](/wiki/layouts/)
