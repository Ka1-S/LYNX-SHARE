---
source: 635e7ab650
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
O FL Studio abre um projeto por vez. O LYNX SHARE pode manter vários abertos lado a lado, por exemplo para copiar uma parte de uma música antiga para uma nova. Cada projeto tem a própria janela.

## Abrir um segundo projeto

1. Escolha `Arquivo › Abrir em nova janela`.
2. Escolha `Abrir...` para um arquivo, `Projeto inicial` para um novo, ou um dos seus projetos recentes.
3. Uma segunda janela do LYNX SHARE abre com esse projeto. A primeira fica como estava.

Cada janela é um programa separado. Se uma delas travar, as outras continuam rodando. Fechar uma não fecha as demais.

## Alternar entre janelas

Quando mais de uma janela está aberta, um menu `Janela` aparece antes de `Ajuda`. Ele lista as janelas abertas pelo nome do projeto, com `(this window)` na atual. Clique em um nome para trazer essa janela para a frente. Um projeto que está tocando por um dispositivo diz isso ao lado do nome.

`Abrir em nova janela...` também está neste menu.

## Só uma janela toca

Um dispositivo de áudio pode ser usado por um programa por vez, então só uma janela toca. Nas outras, uma barra diz `<device> plays in another LYNX SHARE window (<project>): only one program can use this audio device at a time.`

Para ouvir outro projeto:

1. Clique em `Fazer esta janela ser a que toca` na barra, ou escolha-o no menu `Janela`.
2. A janela que estava tocando solta o dispositivo, e esta o assume.

Se a outra janela está gravando ou renderizando, ela recusa e uma dica diz isso. Tente de novo quando terminar. Quando a janela que tocava é fechada, a próxima que quiser o dispositivo o assume.

## Copiar entre janelas

Copiar e colar passam pela área de transferência do sistema, então você pode copiar notas, clipes ou canais em uma janela e colá-los na outra.

## Bom saber

- Não abra o mesmo arquivo de projeto em duas janelas. As duas podem salvar, e vale o último salvamento.
- Dar um clique duplo em um arquivo `.lynx` no seu gerenciador de arquivos enquanto o LYNX SHARE roda abre outra janela no Windows e no Linux. No macOS, o arquivo abre na janela que já está rodando.

## Veja também

- [Configuração de áudio](/wiki/audio-setup/)
- [Instalação](/wiki/install/)
- [Sessões online](/wiki/online-sessions/)
