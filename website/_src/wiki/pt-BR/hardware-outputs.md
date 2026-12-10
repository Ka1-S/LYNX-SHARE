---
source: 5fd4d910c0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Duas ferramentas levam o som do LYNX SHARE para equipamentos reais. `Destino da saída de áudio` envia um insert para as saídas da sua interface de áudio. `Hardware Insert` é um efeito que manda o som para fora, o traz de volta e o alinha com o resto da mixagem.

As duas precisam de um dispositivo de áudio com mais de uma saída ou entrada. Escolha-o primeiro em [Configuração de áudio](/wiki/audio-setup/).

## Enviar um insert para uma saída

1. Abra o [Mixer](/wiki/mixer/) e selecione um insert.
2. No painel de efeitos, clique na caixa de saída na parte de baixo. O menu dela tem o título `Destino da saída de áudio`.
3. Abra `Mandar para saída de hardware (opcional)`. No Master, ele se chama `Saída de hardware`.
4. Escolha um `Par estéreo` ou uma única saída em `Mono (uma saída)`.

O insert continua tocando pelo Master. A saída de hardware é uma cópia extra do sinal dele depois do fader. Ela é atrasada para ficar no tempo com o Master.

Para uma única saída, cada canal tem um pequeno menu:

| Opção | O que sai |
|---|---|
| `Soma de E + D (mono)` | Esquerdo e direito misturados. Um som centralizado mantém o nível |
| `Só o lado esquerdo` | Só o lado esquerdo |
| `Só o lado direito` | Só o lado direito |

`Voltar a só o Master` remove a saída extra. No Master, `Voltar à saída padrão` volta ao primeiro par, e `(nenhum)` desliga a saída própria do Master. Uma opção que o dispositivo não tem aparece como `(ausente)`. A nota sob a lista avisa quando o seu dispositivo tem só 2 saídas.

Use isso para mixagens de fones, controladores de monitor e rigs ao vivo. `Arquivo › Exportar` também pode gravar todas elas em um único arquivo: na janela de exportação, defina `Canais` como `Saídas de hardware, um canal cada (LYNX)`.

## Passar uma faixa por equipamento externo

`Hardware Insert` é um extra do LYNX SHARE. Adicione-o a um slot de efeito como qualquer efeito.

| Controle | O que faz |
|---|---|
| `Enviar`, `Return` | Nível de ida e nível de volta, 24 dB para cada lado |
| `Seco/molhado` | Com o valor padrão, `Seco/molhado` envia só o retorno. Diminua para misturar o original |
| `Inverter` | Inverte a fase do retorno |
| `Saída`, `Output mono` | A saída do dispositivo em que o seu equipamento está ligado, como par ou mono |
| `Entrada`, `Input stereo` | A entrada do dispositivo por onde o retorno volta, como par ou um canal |
| `Ping` | Mede o trajeto de ida e volta |

Faça isto uma vez por configuração:

1. Ligue a saída ao seu equipamento e o equipamento de volta a uma entrada.
2. Escolha `Saída` e `Entrada`. Até você fazer isso, o editor mostra `Escolha a saída e a entrada ligadas ao seu equipamento`.
3. Clique em `Ping`. O LYNX SHARE envia alguns cliques e escuta por eles no retorno. A janela mostra o trajeto de ida e volta em amostras e em milissegundos, e depois `Medido: atraso compensado`.

O trajeto de ida e volta é informado como o atraso do plugin, então as outras faixas são atrasadas na mesma medida e tudo fica no tempo. Se um ping falhar, a janela diz por quê: nenhum clique voltou (verifique o cabo e o nível do retorno), faltaram cliques ou o trajeto não ficou estável.

Se você mudar o dispositivo de áudio ou o tamanho do buffer, o tempo medido deixa de servir. O LYNX SHARE pergunta `Fazer ping agora` ou `Depois` quando percebe isso, e o insert mostra `Medido para outra configuração de áudio`.

## Exportações

Equipamentos externos não rodam mais rápido que a música, então uma exportação normal passa o sinal seco por um Hardware Insert, ainda atrasado para ficar alinhado. Para manter o retorno no arquivo, marque `Renderizar pelo hardware em tempo real` na janela de exportação. A exportação então dura o mesmo que a música, e o transporte deve ser deixado em paz. Veja [Exportação](/wiki/exporting/).

## Veja também

- [Mixer](/wiki/mixer/)
- [Configuração de áudio](/wiki/audio-setup/)
- [Gravação](/wiki/recording/)
