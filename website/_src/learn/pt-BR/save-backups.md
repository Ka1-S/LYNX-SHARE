---
source: 46951eab95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Salvar como

![O projeto salvo como My beat](/assets/img/learn/save-backups-1.webp)

1. Escolha `Arquivo › Salvar como...` e dê um nome ao projeto. Um projeto do LYNX (.lynx) guarda os patterns, o Mixer, os plugins e os ajustes deles, e aponta para os seus samples e gravações, que continuam sendo arquivos à parte.
2. A partir daí `Arquivo › Salvar` (`Ctrl+S`) salva por cima. O arquivo substituído vai para os backups.

## Salvar nova versão

![Salvo como uma nova versão](/assets/img/learn/save-backups-2.webp)

1. Testando uma ideia? `Arquivo › Salvar nova versão` (`Ctrl+N` no layout Pattern, como no FL Studio; `Ctrl+Alt+S` em todos os layouts) salva o projeto como My beat_2, ao lado do primeiro, e você continua trabalhando nele.
2. O LYNX também faz backups enquanto você trabalha, então uma falha ou um erro custa pouco.

## Versões e backups

![A janela Versões](/assets/img/learn/save-backups-3.webp)

1. `Arquivo › Versões...` lista as versões salvas e os backups deste projeto, da mais nova para a mais antiga.
2. Escolha uma e clique em `Abrir como cópia`: ela abre como um projeto novo, ainda não salvo, e os arquivos continuam como estão. `Rótulo...` adiciona uma anotação a ela.
3. `Arquivo › Voltar ao último backup...` troca o projeto aberto pelo backup mais recente dele. O arquivo do projeto só muda quando você salva.

## Salvar uma cópia para um LYNX mais antigo

Um amigo com um LYNX SHARE mais antigo nem sempre consegue abrir um projeto de uma versão mais nova, e um projeto salvo por uma versão mais nova pode não abrir depois que você volta atrás. Nos dois casos, faça uma cópia para a versão mais antiga.

1. Abra o projeto e escolha `Arquivo › Salvar uma cópia para um LYNX mais antigo...`.
2. Em `Para`, escolha a release, por exemplo `LYNX SHARE 0.1.33`. A janela lista o que aquela release não consegue manter. As mudanças de som vêm primeiro, em `Pode soar diferente lá:`, depois `Deixado de fora (o som continua):`. Se aparecer `Nada se perde`, a cópia guarda o projeto inteiro.
3. Clique em `Salvar cópia...` e escolha onde salvar.

O projeto aberto e o arquivo dele não são alterados. A cópia é um arquivo `.lynx` normal. Um efeito ou instrumento que a release antiga não tem vira no lugar dele um substituto desligado ou simples, para que os slots seguintes mantenham a ordem. A lista mostra esses casos.

A janela oferece as releases que mudaram o formato do projeto: 0.1.33, 0.1.32, 0.1.31, 0.1.30, 0.1.28 e 0.1.27. As releases que não estão na lista (0.1.29 e qualquer uma anterior à 0.1.27) não são oferecidas.

## Leve um projeto para outro computador

1. Samples e gravações são arquivos ao lado do `.lynx`, não dentro dele. `Arquivo › Reunir tudo e salvar` copia para a pasta do projeto os que estão fora dela e salva; marque `Arquivo › Sempre reunir e salvar` para fazer isso a cada salvamento.
2. `Arquivo › Exportar › Pacote de loops zipado...` grava um único `.zip` com o projeto e todos os arquivos que ele usa: copie esse arquivo para o outro computador.
3. `Arquivo › Abrir a pasta do projeto` mostra onde estão o projeto e os arquivos dele.

Veja também [Desfazer e histórico](/wiki/undo-history/).
