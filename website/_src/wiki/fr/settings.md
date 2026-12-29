---
source: d48e28015d
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La page Général de la fenêtre Réglages, avec les onglets de page en haut](/assets/img/wiki/settings-general.webp)

La fenêtre Réglages a neuf pages : MIDI, Audio, Général, Fichiers, Thème, Projet et Infos dans l'ordre de FL Studio, puis les pages propres Ableton Link et Extras LYNX. Une version avec le Downloader ajoute la page Downloader. Projet et Infos appartiennent au projet ouvert et sont enregistrées avec lui ; les autres pages appartiennent au programme. Chaque page a sa propre entrée en haut du menu `Options`.

## Modifier un réglage

1. Ouvrez le menu `Options` et choisissez une page, par exemple `Réglages généraux...`.
2. Cliquez sur un autre onglet en haut pour passer à une autre page.
3. Modifiez le réglage. Il s'applique tout de suite, sauf la langue et la police de l'interface, qui s'appliquent au redémarrage de LYNX SHARE.
4. Pour repartir de zéro sur une page, cliquez sur `Réinitialiser cette page` en bas de la fenêtre et confirmez. `Annuler` le rétablit pendant quelques secondes. Ce qui fait de la configuration la vôtre reste : la langue et le style de disposition, les périphériques audio et MIDI, les liaisons de contrôleurs et vos presets de thème enregistrés. Les pages Projet, Infos et Fichiers n'ont pas de réinitialisation.

`F10` ouvre la page MIDI et `F11` la page Infos.

## Audio

`Options › Réglages audio...`. Pilote, périphériques, fréquence d'échantillonnage, taille du tampon et enregistrement. [Configuration audio](/wiki/audio-setup/) décrit cette page. Sous `Enregistrement`, `Format de fichier` propose maintenant aussi `WAV 16 bits (la fréquence d'échantillonnage du périphérique)`.

## MIDI

![La page MIDI : périphériques d'entrée, périphériques de sortie avec synchro maître, et synchro externe](/assets/img/wiki/settings-midi.webp)

`Options › Réglages MIDI...`

| Réglage | Ce qu'il fait |
|---|---|
| Périphériques d'entrée | Chaque périphérique peut être désactivé, n'écouter qu'un seul canal MIDI, et jouer un canal fixe du Channel Rack au lieu des canaux sélectionnés |
| `Type de contrôleur` | Pour chaque périphérique d'entrée : `Détecter automatiquement`, `Contrôleur générique` ou un profil de contrôleur, comme Mackie Control. La ligne à côté nomme le port qui reçoit les voyants et l'écran |
| `Contrôleur MPE` | À la fin de la liste des canaux MIDI d'un périphérique. Chaque note arrive avec son propre bend, son propre timbre et sa propre pression. Une seconde liste règle les canaux membres |
| `Actualiser la liste des périphériques` | Cherche de nouveau les périphériques et relit vos profils de contrôleur |
| `Dossier des profils de contrôleur` | Ouvre le dossier de vos propres profils de contrôleur (`*.lynxctl`) |
| `Envoyer la synchro maître` | Envoie l'horloge MIDI avec Song Position Pointer, ou le MIDI Time Code, à un périphérique de sortie. `Décalage (ms)` l'envoie plus tard ou plus tôt |
| `Envoyer all notes off` | Envoie all notes off au périphérique à l'initialisation et après un export |
| `Synchro sur clock externe` | LYNX SHARE suit l'horloge MIDI de l'entrée choisie : tempo, start, continue, stop et position |
| `Vélocité` | Pour les notes des périphériques MIDI : comme jouée, douce, dure ou fixe |
| `Canal du mode performance` | Les notes de ce canal lancent des clips de la Playlist en mode Performance |
| `Saut vers un marqueur du song` | Les notes de ce canal déplacent le morceau vers un marqueur au lieu d'être jouées |
| `Reprise (mode takeover)` | Un contrôleur ne déplace un paramètre qu'après avoir atteint sa valeur actuelle |
| `La pédale contrôle la fin des notes` | Actif par défaut : les pédales de sustain et de sostenuto retiennent les notes. Désactivé, la pédale va aux plugins |
| `Utiliser une manette de jeu` | Une manette de jeu pilote le transport et peut être liée comme un contrôleur MIDI. Désactivé par défaut |
| Liens | Les liens de contrôleurs de ce projet, puis les globaux, avec `Retirer le lien` et `Tout retirer` |

## Général

`Options › Réglages généraux...`

| Réglage | Ce qu'il fait |
|---|---|
| `Style de disposition` | Disposition Pattern (par défaut), disposition par lancement de clips ou disposition simple |
| `Modèle par défaut`, `Projet au démarrage` | Le modèle qui s'ouvre avec `Fichier › Nouveau`, et ce qui s'ouvre au démarrage : `Projet vide`, `Modèle par défaut` ou `Dernier projet utilisé`. `Fichier › Enregistrer comme modèle...` ajoute les vôtres |
| `Clips de session des sets Live` | Où vont les clips de session d'un set Live importé : la grille de clips, ou la Playlist après l'arrangement |
| `Langue`, `Police de l'interface` | Appliqués au prochain démarrage. La liste des polices affiche chaque police dans son propre caractère |
| `Taille de l'interface`, `Espacement des menus` | Échelle de toute l'interface, et menus compacts ou aérés |
| `Formes d'onde` | Épurées (la couleur du clip) ou aux couleurs spectrales, au choix avec les canaux stéréo séparés |
| `Noms des notes`, `Touches noires` | Noms anglais, germaniques ou en solfège, avec dièses ou bémols |
| `Style des plugins` | L'aspect des fenêtres des plugins intégrés : automatique, ou un seul style pour tous les plugins |
| `Animations`, `Fréquence d'animation` | Les animations de l'interface, et la fréquence de mise à jour de la tête de lecture et des vumètres |
| `Animation ralentie quand LYNX SHARE est en arrière-plan` | Windows et macOS : tant qu'un autre programme a le focus, la tête de lecture et les vumètres bougent au plus 30 fois par seconde (activé par défaut ; économise du CPU) |
| `Dessiner avec le GPU (Direct2D)` | À désactiver si le pilote graphique plante ou si l'écran scintille |
| Démarrage | Écran de démarrage, son de démarrage, et recherche de nouveaux plugins en arrière-plan à chaque démarrage |
| Édition | Clavier de saisie vers piano, éditeurs de canal laissés ouverts, mémorisation du temps de positionnement, bouclage des clips de pattern étirés |
| `Détacher tous les nouveaux plugins` | Actif : la fenêtre d'un plugin que vous ajoutez s'ouvre détachée, au-dessus des panneaux. Désactivé (par défaut) : elle s'ouvre ancrée dans la fenêtre principale |
| `Peinture monophonique dans le piano roll` | Actif : l'outil Peinture remplace les notes sous chaque nouvelle note, et Shift peint par-dessus. Désactivé : l'inverse |
| `Sélectionner automatiquement les modules liés` | Donner le focus à la fenêtre d'un plugin sélectionne sa piste du Mixer. Actif par défaut |
| `Désactiver par défaut la priorité du clavier de saisie` | Pour les plugins que vous ajoutez à partir de là. Désactivé par défaut |
| `Niveaux d'annulation maximum` | 25 à 1000 |
| `Gérer les messages` | Sous `Conseils et avertissements`. Les messages cochés sont affichés. Décochez-en un pour passer sa question |
| Sauvegarde | Fréquence des copies de sauvegarde, nombre conservé par projet, et `Ouvrir le dossier des sauvegardes`. `Demander un nom et un emplacement à l'enregistrement d'un nouveau projet (la fenêtre Enregistrer sous de FL)` réactive la fenêtre Enregistrer sous après `Ne plus afficher ceci` |
| `Exécuter les plugins dans un processus séparé` | Un plugin qui plante n'entraîne pas LYNX SHARE avec lui. Désactivé par défaut |
| `Remplacer les plugins manquants par des équivalents LYNX SHARE` | Actif par défaut. Quand un projet utilise un plugin tiers qui n'est pas installé, le remplaçant de LYNX SHARE se charge avec des réglages équivalents quand il en existe un. Le projet garde le plugin d'origine et le réutilise dès qu'il est installé |
| `Limiter le nombre d'éditeurs de plugins ouverts` | 25 fenêtres d'éditeur de plugin au plus restent ouvertes. Actif par défaut |
| `Rapports de plantage` | Demander après un plantage ou un blocage (par défaut), toujours envoyer ou ne jamais envoyer |
| `Rechercher automatiquement les mises à jour` | La recherche de mises à jour au démarrage, avec `Rechercher maintenant`. Quand la dernière recherche automatique a échoué, une ligne en dessous indique quand et pourquoi |
| `Mode hors ligne (aucune connexion réseau)` | Pas de recherche de mises à jour, d'envoi de rapports de plantage, de téléchargement de modèles ni de session live, dès que vous l'activez et à chaque démarrage. Le titre de la fenêtre indique `(hors ligne)`, et les liens web sont copiés au lieu d'ouvrir votre navigateur. `LYNX_OFFLINE=1` ou `--offline` l'activent pour un seul lancement |

## Thème

`Options › Thème (couleurs, arrière-plan)...`

| Réglage | Ce qu'il fait |
|---|---|
| Liste des thèmes | Choisit un preset. `Importer...` et `Exporter...` lisent et écrivent des fichiers `.lynxtheme`, `Enregistrer le preset...` conserve le thème actuel, `Thème par défaut` remet le thème par défaut |
| `Couleur d'accent`, `Arrière-plan`, `Espace de travail` | Les trois couleurs d'un thème. La couleur de l'espace de travail peut suivre automatiquement l'arrière-plan |
| Image de l'espace de travail | Un PNG, JPEG ou GIF derrière les fenêtres, avec `Ajustement de l'image`, `Opacité de l'image` et `Assombrir l'image` |
| Son de démarrage | Votre propre son de 30 secondes ou moins, ou celui de LYNX SHARE (`Son par défaut`) |

## Fichiers

`Options › Réglages des fichiers (dossiers de recherche)...`

| Réglage | Ce qu'il fait |
|---|---|
| Dossiers de recherche des samples manquants | La fenêtre Fichiers manquants cherche d'elle-même dans ces dossiers et leurs sous-dossiers |
| Dossiers du Browser | Affichés dans la liste des dossiers du Browser, et aussi explorés pour les samples manquants |
| Dossiers de plugins | Analysés à la recherche de plugins par `Options › Rechercher des plugins` |

## Extras LYNX

`Options › Extras LYNX...`. Les ajouts propres à LYNX SHARE, en un seul endroit. Certains qui ne changent que l'apparence sont activés par défaut, ainsi que quelques petits ajouts : les fichiers MIDI déposés sur la Playlist deviennent des clips de pattern, la poignée de gain du clip reste visible, les nouveaux projets de la disposition Clip-launch ont une piste de mixage pour chaque piste, la liste Récents et une ligne par plugin dans les listes de plugins, l'aperçu MIDI, la complétion par Tab et les Téléchargements récents dans le Browser, et, dans la disposition Clip-launch, l'audio déposé suit le tempo. Deux de ceux qui sont activés changent le son : les clips de pattern étirés rejouent leur pattern et, dans la disposition Simple, une boucle déposée prend le tempo et la tonalité trouvés dans son audio. Les autres sont désactivés. **FL-exact** désactive tous les extras sauf deux que FL Studio a aussi : Échap ferme la fenêtre qui a le focus, et l'écran de démarrage. **Recommended** remet chacun à sa valeur par défaut. Chaque interrupteur est le même réglage que dans le menu ou la page que sa ligne nomme, et la ligne de chacun de ceux activés par défaut le dit.

| Réglage | Ce qu'il fait |
|---|---|
| `Mesure de sonie à côté du Master (LYNX)` | Sonie à court terme et intégrée (LUFS) et true peak du Master, avec un bouton Reset |
| `N'afficher que les inserts utilisés` | Masque les inserts du Mixer que rien n'utilise |
| `Garder les liens vers les inserts supprimés, grisés (LYNX)` | Supprimer un insert garde les liens qui y allaient, pour pouvoir les reconnecter |
| `Les groupes du Mixer suivent la Playlist (LYNX)` | Les groupes du Mixer reprennent les groupes de pistes de la Playlist |
| `Couloirs d'automation` | L'automation peut se placer dans des couloirs sous une piste de la Playlist |
| `Règle : mesures du morceau (LYNX)` | La règle du Piano Roll affiche les numéros de mesure de l'endroit du morceau où le pattern joue |
| `Afficher la valeur d'une commande près de la souris au survol (LYNX)` | La valeur s'affiche à côté du curseur, pas seulement dans la barre d'aide |
| `Après l'enregistrement en boucle, seul le dernier passage est lu` | Les passes précédentes restent dessous, en muet |
| `W affiche ou masque la fenêtre de l'appareil sélectionné` | Une touche pour la Vue des appareils |
| `Sélectionner un appareil sélectionne son insert dans le Mixer` | Le Mixer suit l'appareil choisi dans la Vue des appareils |
| `Utiliser une manette de jeu` | Le même interrupteur que sur la page MIDI |
| `Glisser l'en-tête d'une piste déplace la piste (LYNX)` | Activé. Un simple glissé sur l'en-tête d'une piste de la Playlist déplace la piste. Désactivé, seul `Alt`+glissé le fait, comme dans FL Studio |
| `Ctrl+V pastes files copied in the file manager (LYNX)` | Activé. Les fichiers audio ou MIDI copiés dans votre gestionnaire de fichiers sont collés là où un dépôt les placerait : dans la Playlist, le Channel Rack ou le Browser |
| `Glisser un slot d'effet sur un autre insert pour le copier (LYNX)` | Activé. Le nom d'un emplacement glissé hors du panneau d'effets sur une bande copie l'effet avec ses réglages |
| `Enregistrer sous et Enregistrer dans un nouveau dossier de projet utilisent la fenêtre Enregistrer sous (LYNX)` | Désactivé. Pour un projet déjà enregistré, Enregistrer sous utilise la fenêtre Enregistrer sous au lieu de la boîte de dialogue de fichiers |
| `Shift+drag a selected channel's volume or pan knob: every selected channel follows (LYNX)` | Activé. Avec plusieurs canaux sélectionnés dans le Channel Rack, le potard bouge sur chacun d'eux |
| `Les boutons et les interrupteurs de mute d'un canal sélectionné modifient tous les canaux sélectionnés (LYNX)` | Désactivé. La même chose sans `Shift`, aussi pour une réinitialisation et l'interrupteur de mute, comme dans le mixer d'Ableton Live |
| `Téléchargements récents dans le Browser (LYNX)` | Activé. Le Browser liste les fichiers audio qui arrivent dans votre dossier Téléchargements, chacun avec un bouton `Analyser`, et une notification propose d'analyser un nouveau fichier. Voir [Browser](/wiki/browser/#recent-downloads) |
| `L'audio déposé dans la disposition Clip-launch suit le tempo` | Activé. L'audio déposé dans la disposition Clip-launch est calé sur le tempo du projet (Auto-warp), dans la même étape d'annulation que le dépôt |
| `L'audio déposé sur la Playlist suit le tempo (disposition Pattern, LYNX)` | Désactivé. La même chose dans la disposition Pattern, où FL Studio laisse un clip déposé tel quel |

## Projet

![La page Projet : réglages temporels, groove et accordage, base de temps et options de la Playlist](/assets/img/wiki/settings-project.webp)

`Options › Réglages du projet (tempo, signature rythmique)...`

| Réglage | Ce qu'il fait |
|---|---|
| `Réglages temporels` | Division du temps (temps par mesure, steps par temps) ou signature rythmique classique (numérateur et dénominateur) |
| `Tempo`, `Temps par mesure` | Le tempo du projet et les temps dans une mesure |
| `Swing`, `Hauteur générale` | Le taux de swing global et la hauteur générale en cents |
| `Fondus enchaînés automatiques` | Les clips audio qui se chevauchent sur une piste font un fondu enchaîné sur le chevauchement |
| `Fondu par défaut`, `Fondu enchaîné par défaut` | Sous `Fondus et fondus enchaînés de clips` : la durée et la forme des fondus que LYNX SHARE ajoute (5 ms, courbe en S ou droite) et de ses fondus enchaînés (10 ms, courbe en S ou puissance égale). Ce sont vos réglages, pas ceux du projet |
| `Les clips audio importés et déposés reçoivent un fondu d'entrée et de sortie (LYNX)`, `Les clips audio enregistrés reçoivent un fondu d'entrée et de sortie (LYNX)`, `Une coupe donne aux deux morceaux un fondu à l'endroit de la coupe (LYNX)` | Désactivés par défaut, car FL Studio n'en a aucun. Ils sont aussi dans Extras LYNX |
| `Fondu enchaîné à une coupe` | Pas de fondu enchaîné, ou un à gauche de la coupe, à sa droite ou centré sur elle |
| `Ceux de FL (sans fondus)` | Désactive tous les interrupteurs et rétablit les durées et les formes |
| `Fondu du comp` | La durée du fondu enchaîné utilisée pour le comping de prises, en millisecondes |
| `Jouer les notes tronquées dans les clips` | Une note qui commence avant un clip de pattern est jouée depuis le début du clip |
| `Déclic rapide pour les groupes de coupure` | Rampe plus rapide quand les groupes de coupure coupent des notes |
| `Loi de panoramique` | Circulaire (centre à 0 dB, +3 dB du côté vers lequel on panote) ou Triangulaire (le côté le plus fort garde son niveau). Pour les inserts du Mixer et les canaux Sampler |

## Personnaliser

La fenêtre `Personnaliser` n'est pas une page des Réglages. Faites un clic droit sur la barre d'outils et choisissez `Personnaliser la barre d'outils...`, ou faites un clic droit sur l'en-tête d'une piste de la Playlist et choisissez `Éléments de l'en-tête de piste...`.

| Onglet | Ce qu'il fait |
|---|---|
| `Barre d'outils` | Les panneaux de la barre d'outils affichés, leur ordre et leur largeur, et vos propres presets de barre d'outils |
| `Actions épinglées` | Les commandes que vous avez épinglées à la barre d'outils depuis la palette de commandes |
| `En-tête de piste` | Les contrôles qu'affichent les en-têtes de pistes liées de la Playlist, et le volume en fader ou en potard |
| `Menus` | Choisissez un menu principal ou un menu contextuel, puis masquez, déplacez ou colorez ses éléments et ajoutez des séparateurs. `Réinitialiser ce menu` et `Réinitialiser tous les menus` reviennent en arrière. Un élément masqué fonctionne toujours depuis la palette de commandes et avec son raccourci |

## Infos

`Options › Infos du projet...`. Titre, auteur, genre, lien web et commentaires du projet, et `Afficher cette page à l'ouverture du projet`. Le bas indique quand le projet a été créé et le temps de travail.

## Où LYNX garde ses caches

LYNX SHARE garde une partie du travail sur le disque pour que la lecture ou l'ouverture suivante soit plus rapide. Ces fichiers peuvent être supprimés à tout moment. Ils sont refaits quand il le faut, et aucun projet n'en dépend, sauf un cas noté plus bas.

| Quoi | Où | Taille |
|---|---|---|
| Copies étirées des samples (créées quand vous changez le tempo ou la hauteur) | Un dossier nommé `LYNX-cache` dans le dossier temporaire du système | Réduit aux 3/4 de 1 Go quand il dépasse 1 Go, les plus anciennes d'abord |
| Copies décodées des samples qui ne sont pas en WAV, pour une lecture rapide | Le même dossier `LYNX-cache` | Réduit aux 3/4 de 2 Go quand il dépasse 2 Go, les plus anciennes d'abord |
| Images de formes d'onde (`wavecache`) | Dossier de cache de LYNX SHARE (ci-dessous) | 600 fichiers au plus ; les plus anciens partent d'abord |
| Images de plugins pour la liste des plugins (`plugin-thumbs`) | Dossier de cache de LYNX SHARE | Petite |
| Son extrait d'une vidéo, M4A / AAC décodé en WAV, et bips ADR (`video-audio`, `adr`) | Dossier de cache de LYNX SHARE | Aucune limite |

Le dossier de cache de LYNX SHARE est `~/.cache/LYNX` sous Linux (ou sous `$XDG_CACHE_HOME`), `~/Library/Caches/LYNX` sous macOS, et le dossier de réglages `LYNX` sous Windows (`%APPDATA%\LYNX`).

Le nettoyage se fait une fois par session, en arrière-plan. Les fichiers temporaires restants du cache d'étirement qui ont plus d'une heure sont aussi supprimés.

Faites attention à un cas : quand vous envoyez le son d'une vidéo vers la Playlist, le projet pointe vers le WAV extrait dans `video-audio`. Ne videz pas ce dossier tant qu'un projet l'utilise. `Fichier › Tout rassembler et enregistrer` copie ces fichiers dans le projet.

## Nettoyer un projet

Ces commandes suppriment des fichiers d'un projet, et elles demandent d'abord confirmation :

| Commande | Ce qu'elle fait |
|---|---|
| `Fichier › Supprimer les enregistrements inutilisés et enregistrer...` | Supprime les prises de ce projet dans son dossier `Audio/Recorded` qu'aucun canal ni clip n'utilise, puis enregistre. Elles vont à la corbeille quand le système en a une. Enregistrez d'abord le projet. Quand vous fermez un projet qui a des prises qu'il n'utilisera pas, LYNX SHARE pose la même question |
| `Outils › Macros › Purger les clips audio inutilisés` | Supprime les clips audio qui ne sont placés sur aucune piste de la Playlist |
| `Fichier › Tout rassembler et enregistrer` | Copie dans le dossier du projet les fichiers qui viennent de l'extérieur, et enregistre |

Les sauvegardes et les enregistrements automatiques sont dans le dossier `autosave` du dossier de réglages. LYNX SHARE les fait tourner tout seul.

Si un enregistrement est interrompu, un fichier caché nommé comme `.<project>_temp<letters>.lynx` peut rester à côté du projet. C'est une copie partielle. Si le projet lui-même s'ouvre bien, vous pouvez le supprimer.

## Bon à savoir

- La base de temps est fixée à 960 ticks par noire. Les projets de FL Studio y sont convertis.
- Les changements de signature rythmique au fil du morceau ne sont pas sur la page Projet. Ajoutez un marqueur de signature rythmique sur la règle de la Playlist.
- `Exécuter les plugins dans un processus séparé` s'applique aux plugins ouverts à partir de là. Rouvrez le projet pour déplacer les autres.
- Les réglages de mise à jour sont absents de la version Microsoft Store, parce que le Store la met à jour.
- Les raccourcis se trouvent dans `Options › Gérer les raccourcis...`, pas sur une page des Réglages.
- Certains interrupteurs sont dans des menus, pas dans cette fenêtre. `Faible latence à l'enregistrement` est dans le menu des options d'enregistrement à côté du bouton d'enregistrement et dans le menu `Enregistrement sur disque` du Mixer. `Style du clavier` est dans le menu View du Piano Roll.
- La Plugin database est un dossier, `Base de plugins`, dans le dossier `LYNX` de vos documents. Vous pouvez l'organiser dans le gestionnaire de fichiers.

## Voir aussi

- [Configuration audio](/wiki/audio-setup/)
- [Contrôleurs MIDI](/wiki/midi-controllers/)
- [Raccourcis](/wiki/shortcuts/)
- [Plugins](/wiki/plugins/)
- [Dispositions](/wiki/layouts/)
