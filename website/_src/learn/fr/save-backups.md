---
source: 46951eab95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Enregistrer sous

![Le projet enregistré sous My beat](/assets/img/learn/save-backups-1.webp)

1. Choisissez `Fichier › Enregistrer sous...` et donnez un nom au projet. Un projet LYNX (.lynx) garde les patterns, le Mixer, les plugins et leurs réglages, et pointe vers ses samples et ses enregistrements, qui restent des fichiers à part.
2. Ensuite, `Fichier › Enregistrer` (`Ctrl+S`) enregistre par-dessus. Le fichier remplacé part dans les sauvegardes.

## Enregistrer une nouvelle version

![Enregistré comme nouvelle version](/assets/img/learn/save-backups-2.webp)

1. Vous testez une idée ? `Fichier › Enregistrer une nouvelle version` (`Ctrl+N` dans la disposition Pattern, comme dans FL Studio ; `Ctrl+Alt+S` dans toutes les dispositions) enregistre le projet sous My beat_2, à côté du premier, et vous continuez à travailler dedans.
2. LYNX écrit aussi des sauvegardes pendant que vous travaillez, donc un plantage ou une erreur coûte peu.

## Versions et sauvegardes

![La fenêtre Versions](/assets/img/learn/save-backups-3.webp)

1. `Fichier › Versions...` liste les versions enregistrées et les sauvegardes de ce projet, de la plus récente à la plus ancienne.
2. Choisissez-en une et cliquez sur `Ouvrir comme copie` : elle s'ouvre comme un nouveau projet non enregistré, et les fichiers restent tels quels. `Étiquette...` y ajoute une note.
3. `Fichier › Revenir à la dernière sauvegarde...` remplace le projet ouvert par sa sauvegarde la plus récente. Le fichier du projet ne change que lorsque vous enregistrez.

## Enregistrer une copie pour un LYNX plus ancien

Un ami avec un LYNX SHARE plus ancien ne peut pas toujours ouvrir un projet issu d'une version plus récente, et un projet enregistré par une version plus récente peut ne plus s'ouvrir si vous revenez en arrière. Dans les deux cas, faites une copie pour la version plus ancienne.

1. Ouvrez le projet et choisissez `Fichier › Enregistrer une copie pour un ancien LYNX...`.
2. Sous `Pour`, choisissez la version, par exemple `LYNX SHARE 0.1.33`. La fenêtre liste ce que cette version ne peut pas conserver. Les changements de son sont listés en premier sous `Peut sonner différemment là-bas :`, puis `Omis (le son reste) :`. Si elle indique `Rien n'est perdu`, la copie contient tout le projet.
3. Cliquez sur `Enregistrer la copie...` et choisissez où l'enregistrer.

Le projet ouvert et son fichier ne sont pas modifiés. La copie est un fichier `.lynx` normal. Un effet ou un instrument que l'ancienne version n'a pas devient à sa place un remplaçant désactivé ou simple, pour que les emplacements suivants gardent leur ordre. La liste indique ces cas.

La fenêtre propose les versions qui ont changé le format de projet : 0.1.33, 0.1.32, 0.1.31, 0.1.30, 0.1.28 et 0.1.27. Les versions absentes de la liste (0.1.29 et toute version antérieure à 0.1.27) ne sont pas proposées.

## Déplacer un projet sur un autre ordinateur

1. Les samples et les enregistrements sont des fichiers à côté du `.lynx`, pas dedans. `Fichier › Tout rassembler et enregistrer` copie ceux qui sont hors du dossier du projet dans ce dossier et enregistre ; cochez `Fichier › Toujours rassembler et enregistrer` pour le faire à chaque enregistrement.
2. `Fichier › Exporter › Paquet de loops zippé...` écrit un seul `.zip` avec le projet et chaque fichier qu'il utilise : copiez ce fichier sur l'autre ordinateur.
3. `Fichier › Ouvrir le dossier du projet` montre où se trouvent le projet et ses fichiers.

Voir aussi [Annuler et historique](/wiki/undo-history/).
