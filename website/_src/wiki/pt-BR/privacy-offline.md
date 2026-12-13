---
source: 6efa5a9d61
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
O LYNX SHARE não tem telemetria, análise de uso, publicidade, conta nem verificação de licença. Quase tudo fica no seu computador. Esta página lista as poucas vezes em que ele se conecta e como impedir todas elas. A política completa está em [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Com o que o LYNX SHARE se comunica

| O quê | Onde | Quando | Como desligar |
|---|---|---|---|
| Verificação de atualização | A lista pública de releases do GitHub | Alguns segundos após o início, no máximo a cada três horas, e só se você deixou ligada no cartão de boas-vindas | `Opções › Configurações gerais...`, desmarque `Procurar atualizações automaticamente` |
| Download de atualização, `Go back to...` | As releases do projeto no GitHub | Só quando você clica | Não clique |
| Relatório de falha | `lynx-share.com` | Só quando você clica em `Enviar`, ou escolheu `Sempre enviar` | `Opções › Configurações gerais...`, `Relatórios de falha`, `Nunca enviar` |
| Modelo de stems | Hugging Face | Uma vez, só depois que você escolhe `Extrair stems do sample` e concorda com o download. Seu áudio não é enviado | Não concorde |
| Sessão ao vivo | `relay.lynx-share.com` | Só enquanto você está em uma sessão ao vivo. É criptografada de ponta a ponta, e o relay não consegue lê-la | Saia da sessão |

Um pacote (`Enviar projeto...`, `Mesclar uma parte...`) é um arquivo e não usa rede. A opção `Controle remoto` escuta só no seu próprio computador (`127.0.0.1`), e a varredura de plugins e o sandbox são locais.

Links do menu `Ajuda`, da janela Support, de `Informações do projeto` e o link de tradução abrem o seu navegador só quando você clica. Quem faz a conexão, então, é o navegador, não o LYNX SHARE.

Plugins de terceiros são outros programas. Eles podem verificar licenças ou abrir lojas de presets por conta própria, inclusive enquanto são examinados. O LYNX SHARE não consegue impedir isso por dentro.

## Usar offline

Para um computador sem rede, ou para o sandbox de quem empacota o programa, ative o modo offline. Ele vale independentemente do que as configurações disserem.

- Defina a variável de ambiente `LYNX_OFFLINE=1` (`true`, `yes` e `ligado` também funcionam), ou
- inicie o programa com `--offline`, por exemplo `LYNX.exe --offline`.

Assim, o LYNX SHARE não abre nenhuma conexão de rede por conta própria:

- a verificação de atualização não roda, e `Atualizar` e `Go back to...` dizem que o programa está offline;
- `Iniciar sessão ao vivo...` e `Entrar em sessão ao vivo...` ficam esmaecidos, com uma nota;
- um relatório de falha nunca é enviado. Ele espera na pasta de configurações e é enviado depois, se o modo estiver desligado e você concordar;
- o modelo de stems não é baixado. Se já estiver instalado, funciona como de costume. Para usá-lo offline, copie o arquivo para a pasta de modelos.

`Enviar projeto...` e `Mesclar uma parte...` continuam funcionando. O modo não altera nenhuma configuração: sem a variável, a mesma instalação se comporta como antes. Não há chave para ele em Settings. O LYNX SHARE não o liga nem desliga por você.

Sem o modo, o LYNX SHARE também inicia e funciona totalmente sem rede. Nada espera por ela na inicialização, e uma verificação de atualização que falha é silenciosa.

## Veja também

- [Atualizações, canais e como voltar](/wiki/updates/)
- [Sessões online](/wiki/online-sessions/)
- [Linha de comando](/wiki/command-line/)
- [Apoie o projeto](/wiki/support/)
