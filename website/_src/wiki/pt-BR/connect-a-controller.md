---
source: b10a71b4f9
review: machine-translated, native review due in 0.1.36 (round 193a)
---
Qualquer teclado MIDI ou controlador de pads funciona com o LYNX SHARE. Alguns se configuram sozinhos. Os outros pedem alguns cliques por knob ou botão.

## 1. Ative o controlador

1. Conecte o controlador e abra `Opções › Configurações de MIDI...` (`F10`).
2. Marque-o em `Dispositivos de entrada`. Se ele não estiver na lista, clique em `Atualizar lista de dispositivos`.
3. Toque uma tecla. O canal selecionado no [Channel Rack](/wiki/channel-rack/) soa.

Um controlador costuma mostrar duas ou mais portas. A primeira normalmente leva as teclas e os pads. Uma segunda, muitas vezes com `DAW`, `MCU` ou `MIDIIN2` no nome, leva os botões de transporte, os faders e as luzes. Marque as duas.

## 2. Veja se ele se configura sozinho

Olhe `Tipo de controlador` ao lado de cada porta.

- O nome de um perfil entre parênteses: botões, faders, knobs, pads e luzes estão configurados. Vá para o passo 5.
- `Controlador genérico`: seu controlador toca notas. Vincule os outros controles dele como nos passos 3 e 4.

Estes têm um perfil. A maioria funciona por uma segunda porta, e alguns pedem um ajuste no aparelho.

| Controlador | O que fazer primeiro |
|---|---|
| Arturia MiniLab 3 | Ative a porta `MiniLab 3 MCU` dele |
| Arturia KeyLab Essential mk3 | No MIDI Control Center da Arturia, coloque o modo DAW em Mackie Control e ative a porta `MCU/HUI` |
| Novation Launchkey MK3 | Marque a segunda porta dele (`DAW`) |
| Akai APC Key 25 mk2 | Marque a segunda porta dele |
| Akai Fire | Nada. Se ele não for reconhecido pelo nome, escolha `Akai Fire` à mão |
| Korg nanoKONTROL2 | Ligue-o em um modo Mackie Control e depois escolha o tipo dele à mão |
| Outro controlador com modo Mackie Control | Coloque-o nesse modo. Se ele não for reconhecido pelo nome, escolha `Mackie Control Universal` à mão |

Os perfis foram escritos a partir dos documentos dos fabricantes. Eles ainda não foram testados em um aparelho real, então [conte para nós](https://github.com/Ka1-S/LYNX-SHARE/issues) como o seu funciona.

O Akai MPK mini ainda não tem perfil. Vincule-o como nos passos 3 e 4.

## 3. Vincular um knob ou um fader

1. Clique com o botão direito no knob ou fader no LYNX SHARE.
2. Escolha `Vínculo rápido: mova um knob no controlador (LYNX)`.
3. Mova o knob ou fader do seu controlador. Ele fica vinculado, e o vínculo é salvo com o projeto.

Para os knobs de um instrumento, abra o instrumento e faça o mesmo em cada knob.

## 4. Vincular tocar, parar, gravar e clipes

1. Escolha `Opções › Modo de mapeamento MIDI`. No [layout de lançamento de clipes](/wiki/layouts/), pressione `Ctrl+M`.
2. Tudo o que pode ser mapeado fica colorido. Clique em tocar, parar ou gravar. No layout de lançamento de clipes você também pode clicar em um clipe, uma cena ou `Gravação de sessão`.
3. Pressione o botão ou pad do seu controlador.
4. Desligue `Modo de mapeamento MIDI` do mesmo jeito. Agora os mapeamentos funcionam.

Se os botões de transporte do seu teclado podem enviar MMC (MIDI Machine Control), escolha isso no teclado, com o número de dispositivo 127 (todos) ou 0. Tocar, parar e gravar funcionam então sem vincular nada, e retroceder e avançar andam um compasso. Um toque que chega como MMC e também como nota mapeada conta uma vez só. A chave para isso é `Tocar, parar e gravar com botões MMC (LYNX)` nas configurações MIDI, ligada por padrão.

## 5. Tocar clipes com os pads

Escolha `Exibir › Layout › Lançamento de clipes (Ableton Live)` para ver a grade de clipes. Com um Akai APC Key 25 mk2, um Akai Fire ou um Novation Launchkey MK3, os pads mostram uma parte dela. Com qualquer outro controlador, mapeie os pads que quiser como no passo 4.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Mudar os pads de steps para clipes | Shift + Play | Device Lock |
| Tocar um clipe, ou gravar em um slot vazio de uma faixa armada | O pad dele | O pad dele |
| Tocar uma cena | Scene Launch, um botão por fileira | O botão `>` toca a fileira de cima |
| Parar | Um botão de faixa, ou Stop All Clips | Stop / Solo / Mute para todos os clipes |
| Ir para outras faixas e cenas | Shift + os botões de faixa 1 a 4 | Os botões de faixa e de cena |

Um pad aceso contém um clipe. Ele fica verde enquanto o clipe toca, pisca enquanto o clipe espera a vez e fica vermelho enquanto grava.

## 6. Usar um Akai Fire

Os quatro botões de modo escolhem o que os 64 pads fazem.

| Modo | Os pads |
|---|---|
| STEP | Uma linha é um canal, um pad é um passo. Aperte para colocar, aperte de novo para tirar |
| NOTE | Tocam o canal selecionado, como as teclas de um piano ou com uma quarta por linha. Para trocar, aperte SELECT e depois gire |
| DRUM | Tocam os pads do FPC, as fatias de um slicer ou, depois de SELECT, um pad por canal |
| PERFORM | Tocam os clipes da tela: a grade de clipes do layout de lançamento de clipes ou a Playlist no modo performance |

- Gire SELECT para andar pelas linhas. Os botões GRID andam por passos, oitavas ou clipes.
- Segure o pad de um passo e gire um knob para mudar esse passo: velocity, panorama, Mod X ou Mod Y. SELECT continua movendo as linhas enquanto você segura um pad.
- O botão ao lado dos knobs escolhe o que eles controlam: o canal, a trilha do mixer ou o instrumento. User 1 são os controles 1 a 4 do instrumento, User 2 os controles 5 a 8. Um knob que você vinculou à mão segue o seu vínculo nos quatro casos.
- Sem clipes na tela, os pads de PERFORM ficam apagados.

A Akai não publica um mapa MIDI do Fire, então o perfil dele segue a [descrição da SEGGER](https://blog.segger.com/decoding-the-akai-fire-part-1/). Ele também ainda não foi testado em um aparelho real. A telinha não é usada por enquanto.

## Se nada acontecer

- No Windows, muitos controladores só podem ser usados por um programa de cada vez. Feche os outros programas de música e o aplicativo do fabricante e depois clique em `Atualizar lista de dispositivos`.
- As luzes continuam apagadas: leia a linha ao lado de `Tipo de controlador`. Ela mostra a porta para a qual as luzes são enviadas.
- Um knob ou fader de um perfil não faz nada no começo: ele assume quando chega ao valor da tela, para que nada salte. Um que você vinculou à mão muda o valor na hora. Ligue `Captura (modo takeover)` nas configurações MIDI para que ele também espere.

Algo errado com o seu? [Conte para nós](https://github.com/Ka1-S/LYNX-SHARE/issues).

## Veja também

- [Controladores MIDI](/wiki/midi-controllers/)
- [Layouts](/wiki/layouts/)
- [Gravação](/wiki/recording/)
- [Tocar um synth de hardware](/wiki/hardware-synth/)
