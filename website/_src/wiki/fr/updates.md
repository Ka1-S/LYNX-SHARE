---
source: 81cb31fc74
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
LYNX SHARE est mis à jour souvent. Il peut vous dire quand une nouvelle version est sortie, l'installer, et remettre la précédente si la nouvelle ne vous convient pas. Il n'y a ni compte ni serveur LYNX là-dedans : la liste des versions vient de la page publique des releases du projet sur GitHub.

## Comment fonctionne la vérification

La première fois que vous lancez LYNX SHARE, la carte de bienvenue affiche `Rechercher automatiquement les mises à jour`, coché. Rien n'est demandé avant que vous répondiez à la carte. Ensuite, quelques secondes après chaque démarrage, LYNX SHARE lit la liste des versions et compare le numéro le plus récent au sien. La liste est gardée trois heures, donc la vérification ne demande qu'une fois au plus pendant ce temps.

Quand une version plus récente existe, une barre sous la barre d'outils affiche `LYNX SHARE <version> est disponible`. Elle a `Nouveautés`, un bouton `Mettre à jour` (ou `Télécharger...`, voir plus bas), `Ignorer cette version` et un bouton de fermeture qui masque la barre jusqu'au prochain démarrage. `Aide › Nouveautés de cette version...` ouvre les notes de version sur le site.

Pour désactiver la vérification automatique, ouvrez `Options › Réglages généraux...` et décochez `Rechercher automatiquement les mises à jour` dans la section `Mises à jour`. `Rechercher maintenant` à cet endroit et `Aide › Rechercher des mises à jour...` la lancent à tout moment. Si une vérification échoue, seule une vérification manuelle vous le dit ; l'automatique reste silencieuse.

## Canaux

`Options › Réglages généraux...` propose deux canaux dans `Mises à jour`. `Stable (versions finales uniquement)` ne propose que des versions finales. `Bêta (versions de test aussi)` propose aussi des versions de test, qui arrivent plus tôt et peuvent avoir plus de bugs. Tant que vous n'avez pas choisi, une version de test suit le canal Bêta et une version finale le canal Stable. LYNX SHARE ne propose qu'une version dont le numéro est supérieur au vôtre. Un build et sa propre release ont la même version, donc la 0.1.34 ne se voit pas proposer la 0.1.34-beta.

## Ce que fait `Mettre à jour`

| Votre build | Ce qui se passe |
|---|---|
| Installateur Windows | Télécharge le nouvel installateur, propose d'enregistrer votre projet, l'installe et redémarre |
| Zip portable Windows | À partir de la 0.1.36 : télécharge la nouvelle version, propose d'enregistrer votre projet, remplace les fichiers du programme et redémarre. Vos propres fichiers dans le dossier restent. Si le dossier n'est pas modifiable, le zip va dans votre dossier Téléchargements |
| macOS | Télécharge la nouvelle version, propose d'enregistrer votre projet, remplace l'app et redémarre. Si le dossier de l'app n'est pas modifiable, le `.dmg` va dans votre dossier Téléchargements |
| AppImage Linux | Met à jour le fichier AppImage sur place, en ne téléchargeant que ce qui a changé quand c'est possible |
| `.tar.gz` Linux | `Télécharger...` ouvre la page de la release dans votre navigateur |
| Microsoft Store | Le Store le met à jour. Ce build n'a ni vérification ni barre de mise à jour |

Chaque téléchargement est vérifié avec le `SHA256SUMS.txt` de sa release avant d'être utilisé. Un fichier endommagé est refusé. Après une mise à jour de l'AppImage, la barre propose `Supprimer l'ancienne copie...` et demande d'abord confirmation.

## Revenir à la version précédente

`Aide › Revenir à <version>...` (aussi `Options › Réglages généraux...`, `Mises à jour`) installe la version que vous aviez avant la dernière mise à jour. Si LYNX SHARE ne la connaît pas, l'élément indique `Revenir à la version précédente...` et choisit la release la plus récente plus ancienne que la vôtre.

1. Choisissez l'élément. LYNX SHARE dit quelle version il va installer.
2. Cliquez sur `Revenir`. Votre projet est d'abord enregistré et rouvert après le redémarrage.
3. L'ancienne version démarre. La vérification automatique ne vous reproposera pas tout de suite la version que vous avez quittée. `Aide › Rechercher des mises à jour...` le fait toujours.

Les projets enregistrés avec la version plus récente s'ouvrent toujours dans l'ancienne. LYNX SHARE vous prévient quand un projet vient d'une version plus récente. Si quelque chose qu'il contient n'y est pas connu, utilisez `Fichier › Enregistrer une copie pour un ancien LYNX...` avant de revenir en arrière (voir [Enregistrement, versions et sauvegardes](/learn/save-backups/)).

## Hors ligne

Avec `LYNX_OFFLINE=1` ou l'option `--offline`, rien n'est vérifié ni téléchargé. Voir [Confidentialité et mode hors ligne](/wiki/privacy-offline/).

## Voir aussi

- [Installation et mise à jour](/wiki/install/)
- [Confidentialité et mode hors ligne](/wiki/privacy-offline/)
- [Mises à jour](/updates/)
- [Dépannage](/wiki/troubleshooting/)
