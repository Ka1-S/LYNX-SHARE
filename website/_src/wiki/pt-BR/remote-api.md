---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
A Remote API é uma pequena interface local para scripts, editores e outros programas. Com ela, um programa no seu computador pode ler o projeto aberto, tocar e parar, mudar o andamento e editar patterns, canais, plugins e a Playlist. Ela é feita para quem escreve as próprias ferramentas. Você não precisa dela para fazer música.

Vem desligada por padrão e não é a mesma coisa que os [vínculos de controlador](/wiki/midi-controllers/), que ligam um knob a um controlador MIDI.

## Ativar

1. Abra `Opções › Configurações gerais...`.
2. Na seção `Controle remoto`, marque `Deixar outros apps deste PC controlarem o LYNX (API remota)`.
3. A linha embaixo mostra `Controle remoto ativo — clientes locais podem ler e editar este projeto.`

Desmarque a caixa para parar. O listener então fecha e o arquivo que permite aos programas encontrá-lo é removido. Um programa que inicia o LYNX SHARE para você pode definir `LYNX_CONTROL_ENABLED=1` em vez disso.

## O que a torna segura

- Ela escuta só em `127.0.0.1`, o seu próprio computador. Nada na rede consegue alcançá-la. Veja [Privacidade e modo offline](/wiki/privacy-offline/).
- Um programa precisa provar que conhece um segredo que o LYNX SHARE grava em um arquivo privado na pasta de configurações (`control/connection.json`) toda vez que o listener inicia. Só o seu próprio usuário consegue ler esse arquivo. Trate-o como uma senha: nunca o cole em um chat ou em um prompt.
- Um programa que edita o projeto precisa dizer qual projeto e qual revisão leu. Se você mudou algo nesse meio tempo, a edição é recusada com o código `changed` e nada é gravado.
- As alterações são recusadas enquanto você grava ou segura o mouse em um controle. A maioria das edições de patterns, canais, plugins e da Playlist também exige que a reprodução esteja parada.
- Cada edição aceita é um passo no [histórico de desfazer](/wiki/undo-history/), então você pode desfazê-la.

## Para desenvolvedores

A descrição completa está em [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md): o handshake, cada operação, os limites e os códigos de erro. `examples/remote_control.py` no código-fonte é um cliente que usa só a biblioteca padrão do Python. Por padrão, ele só lê o status.

## Veja também

- [Controladores MIDI](/wiki/midi-controllers/)
- [Configurações](/wiki/settings/)
- [Linha de comando](/wiki/command-line/)
