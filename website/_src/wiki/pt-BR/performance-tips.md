---
source: 034d49993c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
O medidor `CPU` na barra de ferramentas mostra quanto de um núcleo do processador o áudio usa. 100 % significa que um núcleo fica ocupado durante todo o tempo que o áudio dura. Quando ele chega perto do topo, o som estala. Os passos abaixo vão do mais rápido ao que mais pesa.

## 1. Descubra o que está pesado

1. Abra `Ferramentas › Monitor de desempenho dos plugins...` (um clique duplo no medidor `CPU` também o abre).
2. Toque a música. Cada plugin ou efeito embutido é uma linha, com `Agora`, `Média`, `Pico`, `Maior` e `Picos`.
3. Clique em uma coluna para ordenar. `Só plugins` oculta os instrumentos e efeitos do próprio LYNX SHARE. `Congelar` para os números para você conseguir lê-los, e `Zerar ao tocar` recomeça as médias cada vez que você aperta play.
4. Olhe `Maior` e `Picos`. Um plugin cuja chamada isolada leva perto da metade do tempo do buffer é o que faz o som engasgar, mesmo que a média dele seja baixa.

Quando o som falha, a dica também nomeia o canal ou efeito mais lento naquele bloco. Veja [Solução de problemas](/wiki/troubleshooting/).

## 2. Smart disable

Um efeito ou instrumento com Smart disable não é chamado enquanto não tem nada a tocar, então custa quase nada quando está em silêncio. Ele vem ligado por padrão.

- Em `Opções › Configurações de áudio...`, a seção `CPU` tem `Desativação inteligente`. Se você desligar, todo efeito é processado o tempo todo, seja qual for a chave dele.
- `Desativação inteligente para novos plugins de instrumento` dá a cada novo canal de instrumento a chave. Um plugin então não é chamado enquanto não recebe notas e o som dele ficou em silêncio por 4 segundos.
- O menu do slot de efeito e o menu da janela do plugin têm `Desativação inteligente` para um plugin só.
- `Ferramentas › Macros › Ativar a desativação inteligente em todos os plugins` liga para todos de uma vez. O LYNX SHARE mostra uma dica com este item quando ele está desligado em muitos efeitos.

Um plugin com cauda longa, como um reverb, continua tocando até a cauda ficar silenciosa. Um plugin que produz som sozinho (um instrumento sem notas, um gerador de ruído) não deve tê-lo ligado.

## 3. Efeitos pesados

A maioria dos efeitos do próprio LYNX SHARE custa pouco. Alguns são bem mais pesados que o resto, principalmente os que modelam muita coisa ou trabalham sobre o espectro inteiro: por exemplo `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism` e os reverbs longos. Vários instrumentos, como `Kepler`, `Morphine` e `Ogun`, também são pesados.

- Use um deles em um bus em vez de em todos os canais.
- Reduza a qualidade ou o oversampling de um efeito pesado enquanto você compõe, e aumente para a exportação.
- `Qualidade de reamostragem` em `Opções › Configurações de áudio...` custa mais com 64 pontos ou mais. Uma exportação sempre usa sinc de 32 pontos.
- Congele um canal pesado: clique nele com o botão direito no Channel rack e escolha `Congelar`. Veja [Channel rack](/wiki/channel-rack/).

## 4. Tamanho do buffer

Em `Opções › Configurações de áudio...`, um `Tamanho do buffer` maior dá mais folga à CPU e menos estalos, e um menor responde mais rápido quando você toca um teclado. Aumente-o enquanto mixa e diminua enquanto grava. Veja [Configuração de áudio](/wiki/audio-setup/).

## 5. Render ahead

`Renderizar adiantado (menos CPU com buffers pequenos)` fica na seção `CPU` de `Opções › Configurações de áudio...`. Vem ligado por padrão. As faixas que ninguém toca ao vivo são renderizadas um pouco à frente em outra thread, então um projeto pesado aguenta um buffer pequeno. As entradas, os canais que você toca e tudo o que eles alimentam continuam em tempo real. Uma edição em uma das outras faixas pode ser ouvida com até cerca de 25 ms de atraso. Se isso incomodar, desligue.

`Processamento multithread dos geradores` e `Processamento multithread do mixer` ficam na mesma seção. Eles podem aumentar o desempenho de CPU em um computador com vários núcleos.

## Qual é o tamanho da diferença?

No computador do autor, os projetos de demonstração do próprio FL Studio, Thief e Exoplanet, tocam no LYNX SHARE com cerca de 0,4 vez a CPU que usam no FL Studio. Um set do Live com reverbs pesados toca com cerca de 0,6 vez a CPU dele no Live. São medições em um só computador, não uma promessa, e os seus plugins decidem o resto.

## Veja também

- [Configure o seu áudio](/learn/audio-setup/)
- [Solução de problemas](/wiki/troubleshooting/)
- [Channel rack](/wiki/channel-rack/)
