---
source: 81cb31fc74
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
O LYNX SHARE é atualizado com frequência. Ele pode avisar quando há uma nova versão, instalá-la e recolocar a anterior se a nova não servir para você. Não há conta nem servidor do LYNX nisso: a lista de versões vem da página pública de releases do projeto no GitHub.

## Como funciona a verificação

Na primeira vez que você inicia o LYNX SHARE, o cartão de boas-vindas mostra `Procurar atualizações automaticamente`, marcado. Nada é consultado antes de você responder ao cartão. Depois disso, alguns segundos após cada início, o LYNX SHARE lê a lista de releases e compara o número mais novo com o próprio. A lista é guardada por três horas, então a verificação consulta no máximo uma vez nesse intervalo.

Quando existe uma versão mais nova, uma barra sob a barra de ferramentas mostra `O LYNX SHARE <version> está disponível`. Ela tem `Novidades`, um botão `Atualizar` (ou `Baixar...`, veja abaixo), `Pular esta versão` e um botão de fechar que esconde a barra até a próxima vez que o programa abrir. `Ajuda › Novidades desta versão...` abre as notas da versão no site.

Para desligar a verificação automática, abra `Opções › Configurações gerais...` e desmarque `Procurar atualizações automaticamente` na seção `Atualizações`. `Procurar agora` ali e `Ajuda › Procurar atualizações...` consultam a qualquer momento. Se uma verificação falhar, só a manual avisa você; a automática fica em silêncio.

## Canais

`Opções › Configurações gerais...` tem dois canais em `Atualizações`. `Estável (só versões finais)` oferece só versões finais. `Beta (versões de teste também)` também oferece versões de teste, que chegam antes e podem ter mais bugs. Até você escolher, uma versão de teste segue o canal Beta e uma versão final segue o Estável. O LYNX SHARE só oferece uma versão com número maior que o da sua. Uma build e a release dela são a mesma versão, então para 0.1.34 não se oferece 0.1.34-beta.

## O que `Atualizar` faz

| Sua build | O que acontece |
|---|---|
| Instalador do Windows | Baixa o novo instalador, pede para salvar o projeto, instala e inicia de novo |
| Zip portátil do Windows | A partir da 0.1.36: baixa a nova versão, pede para salvar o projeto, substitui os arquivos do programa e inicia de novo. Os seus próprios arquivos na pasta ficam. Se não der para gravar na pasta, o zip vai para a sua pasta Downloads |
| macOS | Baixa a nova versão, pede para salvar o projeto, substitui o app e inicia de novo. Se não der para gravar na pasta do app, o `.dmg` vai para a sua pasta Downloads |
| AppImage do Linux | Atualiza o arquivo AppImage no lugar, baixando só o que mudou quando possível |
| Linux `.tar.gz` | `Baixar...` abre a página da release no navegador |
| Microsoft Store | A Store atualiza. Esta build não tem verificação nem barra de atualização |

Todo download é conferido com o `SHA256SUMS.txt` da release antes de ser usado. Um arquivo danificado é recusado. Depois de uma atualização do AppImage, a barra oferece `Excluir a cópia antiga...` e pergunta antes.

## Voltar à versão anterior

`Ajuda › Voltar para a <version>...` (também em `Opções › Configurações gerais...`, `Atualizações`) instala a versão que você tinha antes da última atualização. Se o LYNX SHARE não a conhece, o item aparece como `Voltar para a versão anterior...` e escolhe a release mais nova que seja anterior à sua.

1. Escolha o item. O LYNX SHARE diz qual versão vai instalar.
2. Clique em `Voltar`. Seu projeto é salvo antes e aberto de novo após a reinicialização.
3. A versão mais antiga inicia. A verificação automática não oferece de novo, de imediato, a versão que você deixou. `Ajuda › Procurar atualizações...` ainda oferece.

Projetos salvos com a versão mais nova ainda abrem na mais antiga. O LYNX SHARE avisa quando um projeto vem de uma versão mais nova. Se algo nele não for conhecido ali, use `Arquivo › Salvar uma cópia para um LYNX mais antigo...` antes de voltar (veja [Salvar, versões e backups](/learn/save-backups/)).

## Offline

Com `LYNX_OFFLINE=1` ou a opção `--offline`, nada é verificado nem baixado. Veja [Privacidade e modo offline](/wiki/privacy-offline/).

## Veja também

- [Instalar e atualizar](/wiki/install/)
- [Privacidade e modo offline](/wiki/privacy-offline/)
- [Atualizações](/updates/)
- [Solução de problemas](/wiki/troubleshooting/)
