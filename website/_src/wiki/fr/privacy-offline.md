---
source: 6efa5a9d61
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE n'a ni télémétrie, ni statistiques, ni publicité, ni compte, ni vérification de licence. Presque tout reste sur votre ordinateur. Cette page liste les rares fois où il se connecte, et comment toutes les arrêter. La politique complète est [PRIVACY.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Ce que LYNX SHARE contacte

| Quoi | Où | Quand | Comment le désactiver |
|---|---|---|---|
| Vérification des mises à jour | La liste publique des releases de GitHub | Quelques secondes après le démarrage, au plus toutes les trois heures, et seulement si vous l'avez laissée activée dans la carte de bienvenue | `Options › Réglages généraux...`, décochez `Rechercher automatiquement les mises à jour` |
| Téléchargement d'une mise à jour, `Go back to...` | Les releases du projet sur GitHub | Seulement quand vous cliquez | Ne cliquez pas |
| Rapport de plantage | `lynx-share.com` | Seulement quand vous cliquez sur `Envoyer`, ou avez choisi `Toujours envoyer` | `Options › Réglages généraux...`, `Rapports de plantage`, `Ne jamais envoyer` |
| Modèle de stems | Hugging Face | Une fois, seulement après avoir choisi `Extraire les stems du sample` et accepté le téléchargement. Votre audio n'est pas envoyé | N'acceptez pas |
| Session live | `relay.lynx-share.com` | Seulement pendant que vous êtes dans une session live. Elle est chiffrée de bout en bout, et le relais ne peut pas la lire | Quittez la session |

Un paquet (`Envoyer le projet...`, `Fusionner une partie...`) est un fichier et n'utilise aucun réseau. L'option `Contrôle à distance` n'écoute que sur votre propre ordinateur (`127.0.0.1`), et l'analyse des plugins et le sandbox sont locaux.

Les liens du menu `Aide`, de la fenêtre Support, de `Infos du projet` et le lien de traduction n'ouvrent votre navigateur web que quand vous cliquez dessus. C'est alors le navigateur, et non LYNX SHARE, qui établit la connexion.

Les plugins tiers sont d'autres programmes. Ils peuvent vérifier des licences ou ouvrir des boutiques de presets par eux-mêmes, y compris pendant leur analyse. LYNX SHARE ne peut pas l'empêcher de l'intérieur.

## Travailler hors ligne

Pour un ordinateur sans réseau, ou le sandbox d'un packageur, activez le mode hors ligne. Il reste actif quels que soient les réglages.

- Définissez la variable d'environnement `LYNX_OFFLINE=1` (`true`, `yes` et `activé` fonctionnent aussi), ou
- démarrez le programme avec `--offline`, par exemple `LYNX.exe --offline`.

LYNX SHARE n'ouvre alors aucune connexion réseau de lui-même :

- la vérification des mises à jour ne s'exécute pas, et `Mettre à jour` et `Go back to...` indiquent que le programme est hors ligne ;
- `Démarrer une session en direct...` et `Rejoindre une session en direct...` sont grisés avec une note ;
- un rapport de plantage n'est jamais envoyé. Il attend dans le dossier des réglages et part plus tard, si le mode est désactivé et que vous êtes d'accord ;
- le modèle de stems n'est pas téléchargé. S'il est déjà installé, il fonctionne comme d'habitude. Pour l'utiliser hors ligne, copiez le fichier dans le dossier des modèles.

`Envoyer le projet...` et `Fusionner une partie...` fonctionnent toujours. Le mode ne modifie aucun réglage : sans la variable, la même installation se comporte comme avant. Il n'y a pas d'interrupteur pour cela dans les Réglages. LYNX SHARE ne le démarre ni ne l'arrête pour vous.

Sans le mode, LYNX SHARE démarre et fonctionne aussi pleinement sans réseau. Rien n'attend le réseau au démarrage, et une vérification de mise à jour qui échoue est silencieuse.

## Voir aussi

- [Mises à jour, canaux et retour en arrière](/wiki/updates/)
- [Sessions en ligne](/wiki/online-sessions/)
- [Ligne de commande](/wiki/command-line/)
- [Soutenir le projet](/wiki/support/)
