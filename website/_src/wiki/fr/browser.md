---
source: 39fa82e8c1
---
![Le Browser à gauche avec ses trois onglets, la zone de recherche, l'arborescence des dossiers et la bande d'aperçu](/assets/img/wiki/browser-tree.webp)

Le Browser liste vos dossiers de samples, le contenu du projet en cours et les plugins que LYNX SHARE connaît. Appuyez sur `Alt+F8` pour l'afficher ou le masquer. `F8` seul ouvre le sélecteur de plugins, une vue séparée en plein écran qui montre tous les instruments et tous les effets.

## Charger un sample dans le projet

1. Appuyez sur `Alt+F8` pour afficher le Browser.
2. Dans l'onglet `TOUT`, cliquez sur un dossier pour l'ouvrir.
3. Cliquez sur un fichier audio pour l'écouter. `Up` et `Down` parcourent les fichiers et lisent un aperçu de chacun.
4. Glissez le fichier sur le [Channel Rack](/wiki/channel-rack/) pour obtenir un nouveau canal avec le sample, ou faites un clic droit dessus et choisissez `Ouvrir dans un nouveau canal`.
5. Ou glissez le fichier sur la [Playlist](/wiki/playlist/) pour obtenir un clip audio.

## Onglets

| Onglet | Contenu |
|---|---|
| ALL | Le projet en cours, la base de plugins et tous les dossiers de samples |
| PROJECT | Uniquement ce que le projet en cours utilise : patterns, effets, générateurs, automation, fichiers audio |
| STARRED | Les fichiers et dossiers que vous avez marqués d'une étoile (clic droit, puis `Favori`) |

## Parcourir et écouter

- Cliquez sur un dossier pour l'ouvrir ou le fermer. Un clic droit ouvre un menu (tout replier, afficher dans le gestionnaire de fichiers).
- Cliquez sur un fichier audio pour l'écouter. La bande d'aperçu sous la liste affiche sa forme d'onde. Cliquez sur la bande pour réécouter le fichier, ou glissez-en depuis elle comme s'il s'agissait du fichier.
- Le panneau au-dessus de la bande d'aperçu indique la date, la taille et le chemin du fichier sélectionné.
- Tous les fichiers audio que LYNX SHARE peut charger sont listés : WAV, AIFF, FLAC, OGG, Opus, audio WebM / Matroska, MP3, WavPack, M4A et AAC. Le filtre `Audio` et le menu Types de fichiers utilisent la même liste.

## Utiliser un sample

| Action | Effet |
|---|---|
| Double-clic | Réécoute le fichier, comme dans FL Studio. Avec l'extra LYNX `Double-clic sur un sample du Browser pour l'ajouter dans un nouveau canal (LYNX)`, il ajoute un nouveau canal avec le sample, et toujours dans la disposition Clip-launch |
| Clic droit › `Ouvrir dans un nouveau canal` | Nouveau canal avec le sample |
| Glisser vers le Channel Rack | Nouveau canal, ou déposez sur une ligne pour le charger à cet endroit |
| Glisser vers la Playlist | Clip audio |
| `Enter` | Charge le fichier dans le canal sélectionné |
| `Shift+Up` / `Shift+Down` | Passe au fichier précédent ou suivant et le charge dans le canal sélectionné |

La dernière action permet d'essayer différents samples sur place pendant que le pattern joue.

Le menu du clic droit sur un sample propose aussi `Envoyer vers la Playlist comme clip audio`, `Ouvrir dans un nouveau canal Sampler`, `Ouvrir dans un nouveau canal Fruity Granulizer`, `Ouvrir dans un nouveau canal Fruity Slicer`, `Ouvrir dans un nouveau canal Slicex` et `Analyser le sample...` (ci-dessous).

## Autres types de fichiers

- **Projet** : un double-clic l'ouvre.
- **Fichier MIDI** : un double-clic l'ouvre comme un projet.
- **SoundFont ou SFZ** : un clic en donne un aperçu, un double-clic crée un canal LYNX Soundfont (ou le charge dans celui qui est sélectionné). Pour un `.sf2` ou un `.sf3`, clic droit › `Ouvrir dans DirectWave` ouvre le preset dans un nouveau canal DirectWave et `Envoyer vers le DirectWave sélectionné` le charge dans le canal DirectWave sélectionné.
- **Instrument DirectWave, GigaStudio ou Kontakt** (`.dwp`, `.dwb`, `.gig`, `.nki` non protégé) : un double-clic, ou clic droit › `Ouvrir dans un nouveau canal`, crée un canal DirectWave avec cet instrument, et `Envoyer vers le canal sélectionné` le charge dans le canal DirectWave sélectionné. Un `.gig` qui contient plusieurs instruments demande lequel ouvrir. Les bibliothèques Kontakt protégées sont refusées.
- **Preset de Mixer** : un double-clic le charge sur les inserts du Mixer sélectionnés, ou glissez-le sur un insert.
- **Preset d'effet** : glissez-le sur un insert du Mixer.

## Base de plugins

L'entrée Base de plugins liste les instruments et effets intégrés de LYNX SHARE ainsi que les plugins installés. `Shift+F8` y saute directement.

- Double-cliquez sur un instrument pour l'ajouter comme nouveau canal, ou glissez-le sur le Channel Rack.
- Double-cliquez sur un effet pour l'ajouter à l'insert du [Mixer](/wiki/mixer/) sélectionné, ou glissez-le sur un insert ou sur un slot d'effet.
- Faites un clic droit sur un plugin et choisissez `Renommer...` pour le renommer. Aucune touche n'est attribuée par défaut : `F2` est la touche de FL Studio pour le résultat de recherche précédent.
- Faites un clic droit sur un plugin et choisissez `Déplacer vers le dossier` pour ranger les plugins dans des dossiers. Le menu des slots du Mixer et le menu d'ajout du Channel Rack listent alors chaque dossier de premier niveau.
## Analyser un sample

![Le panneau Analyser un sample : tempo, tonalité, durée en mesures et sonie d'une boucle, avec des boutons pour les utiliser dans le projet](/assets/img/wiki/analyse-sample.webp)

`Outils › Analyser le sample...` ouvre un panneau qui lit un fichier audio et vous dit comment l'utiliser dans le projet. Il s'ouvre aussi depuis le menu du clic droit d'un sample dans le Browser, le menu d'un clip audio dans la Playlist, le menu d'un canal du Channel Rack et le bouton `Analyser` d'un téléchargement récent. Déposez un fichier ou un lien sur le panneau, ou cliquez sur `Ouvrir un fichier...`.

| Ligne | Ce qu'elle indique |
|---|---|
| `Tempo` | Le tempo en BPM et le degré de certitude de la lecture, d'après les données de tempo du fichier, son nom ou son audio. ÷2 et ×2 corrigent une lecture à la moitié ou au double de la vitesse |
| `Tonalité` | La tonalité avec son code Camelot et sa tonalité relative, ainsi que la tonalité et la gamme à régler dans NewTone ou Auto-Tune |
| `Durée` | La durée en mesures au tempo du projet et au tempo propre du fichier |
| `Loudness` | La loudness intégrée (LUFS) et le true peak |

- `Utiliser dans le projet` règle le tempo et la tonalité du projet sur ceux du sample (ceux qui sont cochés ; une étape d'annulation chacun).
- `Caler sur le tempo du projet` cale le clip sur le tempo du projet en gardant sa hauteur (Auto-warp). Un fichier est d'abord ajouté à la Playlist.
- Glissez la forme d'onde vers la Playlist ou le Channel Rack, ou utilisez `Envoyer à la Playlist`, `Modifier dans l'éditeur audio...`, `Notes...` (Convertir en MIDI) et, pour un clip de la Playlist, `Stems...`.

L'analyse se fait en arrière-plan et est mémorisée pour chaque fichier : en le rouvrant, les valeurs s'affichent aussitôt.

## Téléchargements récents

L'entrée `Téléchargements récents`, après la Base de plugins, liste les fichiers audio arrivés dans votre dossier Téléchargements au cours des 30 derniers jours, les plus récents d'abord, ainsi que les fichiers enregistrés par `Récupérer de l'audio depuis un lien...`. Les téléchargements inachevés sont exclus. Pointez un fichier et cliquez sur `Analyser` pour l'ouvrir dans le panneau d'analyse.

Le dossier n'est surveillé qu'après la première ouverture de l'entrée, avec les notifications de changement du système. Quand un nouveau fichier audio arrive, une notification propose de l'analyser. Faites un clic droit sur l'entrée pour `Ouvrir le dossier Téléchargements`, `Ouvrir le dossier Downloaded de LYNX`, `Récupérer de l'audio depuis un lien...` et `Hide Recent downloads (Settings › LYNX extras)`. L'interrupteur est `Téléchargements récents dans le Browser (LYNX)` dans les extras LYNX, activé par défaut.

## Récupérer de l'audio depuis un lien

`Outils › Récupérer de l'audio depuis un lien...`, le champ `Récupérer depuis un lien` du panneau d'analyse ou un lien déposé sur le panneau enregistrent un fichier du web dans `Documents/LYNX/Downloaded`, le listent dans Téléchargements récents et l'analysent.

- Il accepte les liens directs vers des fichiers audio (`.wav`, `.mp3`, `.flac`, `.ogg`, `.m4a` et les autres types audio) et les éléments d'Internet Archive, dont il prend le premier fichier audio d'origine.
- Tout le reste est refusé : téléchargez-le avec votre navigateur et LYNX SHARE le liste dans Téléchargements récents.
- Un fichier qui s'avère ne pas être de l'audio est supprimé. Rien n'est récupéré en mode hors ligne, et rien n'est écrasé.

Ne récupérez et n'utilisez que de l'audio dont vous avez les droits : vous en êtes responsable, ainsi que du respect des conditions du site.


## L'onglet PROJECT

Les patterns listés ici se sélectionnent d'un clic pour en faire le pattern actuel, s'ouvrent d'un double-clic dans le [Piano Roll](/wiki/piano-roll/) ou se glissent dans la Playlist. La section du projet en cours liste aussi l'historique des annulations : cliquez sur une étape pour y revenir.

## Recherche

Appuyez sur `Ctrl+F` pour placer le curseur dans la zone de recherche. Elle cherche dans le dossier sélectionné (ou dans tous les dossiers) et en dessous. Dans l'onglet PROJECT, elle cherche dans les éléments du projet.

Tous les mots doivent correspondre. La zone accepte aussi `OR`, un signe moins pour exclure un mot et les jokers `*` :

```
kick -loop
snare OR clap
hat*.wav
```

Les dossiers sont indexés en arrière-plan. `Actualiser l'index de recherche` dans le menu du Browser reconstruit l'index.

## Vos propres dossiers

Utilisez `Ajouter un dossier` dans la liste des dossiers du Browser pour ajouter un dossier de samples, de projets ou de SoundFonts. `Options › Réglages des fichiers (dossiers de recherche)` contient les dossiers de recherche.

## Touches

Les flèches, `Enter`, `F2` et `F3` demandent que le Browser ait le focus.

| Commande | Touche | Effet |
|---|---|---|
| Afficher le Browser | `Alt+F8` | Affiche ou masque le Browser |
| Sélecteur de plugins | `F8` | Ouvre le sélecteur de plugins en plein écran |
| Base de plugins | `Shift+F8` | Saute à l'entrée Base de plugins |
| Recherche | `Ctrl+F` | Place le curseur dans la zone de recherche |
| Parcourir et écouter | `Up` / `Down` | Sélectionne le fichier précédent ou suivant et le lit |
| Fermer un dossier | `Left` | Ferme un dossier ou remonte à son parent |
| Ouvrir le dossier | `Right` | Ouvre un dossier |
| Charger | `Enter` | Charge le fichier dans le canal sélectionné |
| Parcourir et charger | `Shift+Up` / `Shift+Down` | Passe au fichier précédent ou suivant et le charge dans le canal sélectionné |
| Résultat précédent | `F2` / `Shift+F3` | Sélectionne l'élément précédent qui correspond à la recherche |
| Résultat suivant | `F3` | Sélectionne l'élément suivant qui correspond à la recherche |
| Replier l'arborescence | `Ctrl+Up` | Ferme tous les dossiers |

## À savoir

- Retirer un dossier de la liste ne le supprime pas du disque.
- `F8` et `Alt+F8` sont deux choses différentes. `F8` ouvre le sélecteur de plugins, `Alt+F8` le Browser.
- Les résultats de recherche viennent d'un index construit en arrière-plan. `Actualiser l'index de recherche` dans le menu du Browser le reconstruit.
- `Enter` charge le fichier dans le canal sélectionné. Un double-clic sur un sample ne fait que l'écouter, sauf si l'extra LYNX `Double-clic sur un sample du Browser pour l'ajouter dans un nouveau canal (LYNX)` est activé (la disposition Clip-launch l'ajoute toujours).

## Voir aussi

- [Channel Rack](/wiki/channel-rack/)
- [Plugins tiers](/wiki/plugins/)
- [Formats de fichiers](/wiki/file-formats/)
- [Historique des annulations](/wiki/undo-history/)
- [Instruments et effets](/instruments-and-effects/)
