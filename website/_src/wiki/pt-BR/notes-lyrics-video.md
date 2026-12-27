---
source: 34e958171d
review: machine-translated, native review due in 0.1.36 (round 190zc-D); export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
O LYNX SHARE guarda texto e imagem junto com a música: suas notas, a letra da música e um vídeo para trabalhar em cima. Tudo isso é salvo no projeto.

## Notas

Abra a janela de notas pelo menu `Exibir`. A caixa no topo escolhe a que as notas pertencem: `Este projeto`, a faixa selecionada da Playlist, o insert selecionado do Mixer, o último marcador no cursor de reprodução ou antes dele, ou o clipe selecionado da Playlist. O texto segue a seleção, então cada faixa, insert, marcador e clipe guarda as próprias notas.

- `Encaixar` coloca a janela ao lado da Playlist, e `Destacar` a abre de novo em uma janela própria.
- As notas do projeto são o mesmo texto do painel de letras e dos comentários do projeto. Em um `.flp`, são os comentários do FL Studio.

## Letras

`Exibir › Letra` abre um painel para a letra da música, com seções e contagem de palavras. No layout Simples, o botão `Letra` na barra de título da linha do tempo o abre. Deixe-o aberto enquanto grava para ter a letra à sua frente.

## Vídeo

1. Escolha `Arquivo › Importar › Arquivo de vídeo...`. O vídeo vai para uma faixa de vídeo na Playlist.
2. Clique com o botão direito no cabeçalho da faixa de vídeo e escolha `Abrir a janela de vídeo`, ou escolha `Janela de vídeo` no menu `Exibir`. A imagem toca em sincronia com a música e segue a posição de reprodução quando você a arrasta.
3. Clique com o botão direito no clipe de vídeo para `Extrair o som para um clipe de áudio`, ou arraste as bordas para apará-lo. `Alt` durante o arraste sai da grade de quadros.

Embaixo da imagem ficam um quadro para trás, tocar / parar e um quadro para a frente, o timecode e o número do quadro. As setas para a esquerda e para a direita andam um quadro enquanto a janela de vídeo está com o foco, e a barra de espaço toca como na janela principal. O número conta os quadros desde o começo da música na taxa de quadros do projeto, também onde o timecode drop-frame pula números.

Clique com o botão direito na janela de vídeo para `Manter a proporção`, `Sempre no topo`, `Tela cheia` e `Timecode gravado na imagem`. A janela volta com o mesmo tamanho e no mesmo lugar quando você abre o projeto de novo.

A importação usa os decodificadores do sistema no Windows e no macOS, e precisa do FFmpeg no Linux. Para gravar o vídeo de volta com a sua mixagem, marque `Vídeo (MP4)` em `Salvar também` na janela de exportação. Isso precisa do FFmpeg em todos os sistemas. Veja [Exportação](/wiki/exporting/) e [Solução de problemas](/wiki/troubleshooting/).

## Relacionados

- [Layouts](/wiki/layouts/)
- [Formatos de arquivo](/wiki/file-formats/)
- [Vindo do BandLab, FL Studio Mobile ou GarageBand](/wiki/coming-from-bandlab/)
