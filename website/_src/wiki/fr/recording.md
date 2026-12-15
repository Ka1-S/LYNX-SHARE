---
source: 8bdc0bcf95
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La fenêtre d'enregistrement demande quoi enregistrer : de l'audio, des notes et de l'automation, tout, ou de l'audio dans l'éditeur audio](/assets/img/wiki/record-dialog.webp)

Le bouton d'enregistrement du transport, ou la touche `R`, active l'enregistrement. La première fois, une fenêtre vous demande ce que vous voulez enregistrer. L'audio va dans la [Playlist](/wiki/playlist/) sous forme de clips audio. Les notes vont dans le pattern actuel. Les contrôles que vous bougez deviennent de l'automation.

## Enregistrer un microphone ou un instrument

1. Ouvrez `Options › Réglages audio...` et choisissez un périphérique d'entrée.
2. Ouvrez le [Mixer](/wiki/mixer/) (`F9`) et sélectionnez un insert vide.
3. Cliquez sur la zone d'entrée au-dessus des emplacements d'effets de l'insert et choisissez une entrée. Les paires stéréo viennent en premier, les canaux simples sont marqués `(mono)`.
4. Cliquez sur le bouton d'armement à côté de la zone d'entrée, ou sur le point dans la rangée d'icônes sous la tranche de l'insert.
5. Appuyez sur `R` et choisissez `Audio, dans la Playlist sous forme de clip audio`.
6. Appuyez sur lecture si elle n'a pas démarré toute seule, puis jouez.
7. Appuyez sur stop. La prise est un clip audio dans la Playlist.

`Shift+R` fait les étapes 4 à 6 en une seule touche : il arme l'insert sélectionné, enregistre l'audio uniquement et lance la lecture. Appuyez de nouveau pour arrêter.

Un insert armé n'a pas besoin d'entrée. Sans entrée, il enregistre l'audio qui lui est routé (samples, instruments, autres inserts) à la position choisie dans le menu de la zone d'entrée, `Après l'EQ` par défaut, ce qui vous permet de bouncer un insert en clip pendant que vous écoutez. Avec une entrée en plus, la prise contient l'entrée et l'audio routé ensemble, comme dans FL Studio.

Quand vous choisissez une entrée pour un insert qui enregistre plus que cette entrée (les autres canaux qui lui envoient du signal sont enregistrés aussi), LYNX SHARE demande, comme FL Studio, s'il faut passer à `Entrée externe seule`. Répondez `Oui` pour enregistrer l'entrée seule sur cet insert.

## Enregistrement audio en un clic

`Outils › Enregistrement audio en un clic` lance une prise en une seule étape, comme dans FL Studio. Cela agit sur l'insert du mixer sélectionné. Si le Master ou rien n'est sélectionné, il prend le premier insert qui a une entrée, ou sinon un insert libre.

| Commande | Ce qu'elle fait |
|---|---|
| `Dans l'éditeur/enregistreur audio Edison` | Place Edison sur l'insert, réglé pour enregistrer au démarrage de la lecture, et lance la lecture. Voir [Mixer](/wiki/mixer/) |
| `Dans la playlist comme clip audio` | Passe en mode Song, arme l'insert, demande son entrée s'il n'en a pas, et lance l'enregistrement et la lecture. Les inserts déjà armés enregistrent tels quels |

## Ce que propose la fenêtre d'enregistrement

| Choix | Ce qu'il fait |
|---|---|
| `Audio, dans la Playlist sous forme de clip audio` | Arme l'insert du mixer sélectionné et demande son entrée s'il n'en a pas |
| `Notes et automation` | Enregistre les notes d'un clavier MIDI ou du clavier de saisie, et les contrôles que vous bougez |
| `Tout` | Les notes, l'automation et l'audio des inserts armés |
| `Audio, dans l'éditeur audio` | Enregistre l'entrée dans un nouvel éditeur audio pendant que le morceau joue |

Cochez `Ne plus demander` pour conserver votre choix. Ensuite, faites un clic droit sur le bouton d'enregistrement pour accéder au filtre d'enregistrement : `Automation`, `Notes`, `Audio`, `Clips`, et `Demander quoi enregistrer au début de l'enregistrement` pour faire revenir la fenêtre.

## La zone d'entrée d'un insert

![Le Mixer avec l'insert 3 armé et sa zone d'entrée réglée sur les entrées 1 et 2](/assets/img/wiki/mixer-input.webp)

| Réglage | Ce qu'il fait |
|---|---|
| `Source d'entrée audio` | L'entrée du périphérique que cet insert joue et enregistre, ou `(aucun)` |
| `Enregistrer` | Où la prise est captée : `Entrée externe seule`, `Entrée externe et du Mixer`, `Après les effets`, `Après l'EQ`, `Après le niveau et le panoramique` ou `Après la piste` |
| `Enregistrer aussi l'entrée sèche en seconde prise (LYNX)` | Conserve l'entrée non traitée à côté d'une prise traitée |
| `Monitoring de l'entrée externe` | `Désactivé`, `Si armé`, `Auto (si armé, pas pendant la lecture)` ou `Actif` |
| `Protection d'enregistrement (ne peut pas être armé)` | Protège l'insert contre un armement accidentel |

## Enregistrer des notes

Les notes viennent d'un clavier MIDI, du clavier de saisie (`Ctrl+T`) ou du clavier tactile, et vont dans les canaux sélectionnés du pattern actuel. Voir [Contrôleurs MIDI](/wiki/midi-controllers/).

- `Mélanger les notes enregistrées` (`Ctrl+B`) choisit entre overdub et remplacement. Activé, les nouvelles notes s'ajoutent à celles du pattern. Désactivé, les anciennes notes d'un canal enregistré sont effacées.
- `Quantifier les notes enregistrées sur le magnétisme global` se trouve dans les options d'enregistrement.
- `Saisie pas à pas` (`Ctrl+E`) fonctionne à l'arrêt : chaque note que vous jouez entre dans le pattern, un pas de magnétisme après l'autre. Comme dans FL Studio, `Numpad *` saute un pas (un silence) et `Numpad /` revient d'un pas. Maintenez une note et appuyez sur `Numpad *` pour l'allonger d'un pas à chaque fois. La pédale de sustain saute aussi un pas. Voir [Step edit](/wiki/piano-roll/#step-edit-enter-notes-one-by-one).
- `Capturer le MIDI` (`Ctrl+Shift+Alt+R`) place dans le pattern les notes que vous venez de jouer, même si l'enregistrement était désactivé. Voir [Récupérer ce que vous venez de jouer](#capture-what-you-just-played).
- La pédale de sustain (CC 64) et la pédale sostenuto (CC 66) maintiennent les notes que vous jouez, et une note enregistrée dure jusqu'au relâchement de la pédale. Un canal Layer transmet la pédale à ses canaux. Avec `La pédale contrôle la fin des notes` désactivé dans `Options › Réglages MIDI...`, la pédale est envoyée aux plugins comme contrôleur.
- En mode Song, les notes enregistrées dans un clip de pattern plus long que son pattern restent là où vous les avez jouées, et le pattern s'allonge. La prise n'est pas repliée sur les premières mesures du pattern. Avec `Les clips de pattern étirés bouclent leur pattern (LYNX)` activé, seules les notes jouées sur des mesures qui avaient déjà des notes vont dans la boucle.

Les contrôles que vous bougez pendant l'enregistrement sont écrits sous forme de clips d'automation en mode Song et d'événements de pattern en mode Pattern. Voir [Automation](/wiki/automation/).

## Options d'enregistrement

Les options sont dans `Options › Enregistrement` et dans le menu du clic droit du bouton d'enregistrement.

| Commande | Touche | Ce qu'elle fait |
|---|---|---|
| `Décompte` | `Ctrl+P` | Désactivé, 1 mesure, 2 mesures ou 4 mesures de métronome avant le début de l'enregistrement. `Ctrl+P` alterne entre désactivé et la durée choisie en dernier. Le choix est conservé à la fermeture du programme ; une nouvelle installation commence à 1 mesure, comme FL Studio |
| `Métronome` | `Ctrl+M` | Un clic pendant la lecture |
| `Attendre la première note pour démarrer` | `Ctrl+I` | L'enregistrement attend que vous jouiez |
| `Enregistrement en boucle` | aucune | L'enregistrement boucle au lieu de continuer tout droit |
| `Audio : punch in/out sur la région de boucle` | aucune | Joue à travers la région de boucle et ne garde que l'audio qui s'y trouve |
| `Audio : pre-roll` et `post-roll` | aucune | Désactivé, 1, 2 ou 4 mesures jouées avant le punch-in et après le punch-out |
| `L'enregistrement lance la lecture` | aucune | Activer l'enregistrement appuie aussi sur lecture |
| `Désarmer les inserts à l'arrêt de l'enregistrement` | aucune | Les inserts armés sont libérés après chaque prise |

`Faible latence à l'enregistrement` se trouve dans le menu du clic droit du bouton d'enregistrement et dans le menu d'insert du Mixer sous `Enregistrement sur disque`. Il est désactivé par défaut. Tant qu'un insert avec une entrée est armé, ou que son monitoring est sur `Actif`, les effets qui ajoutent de la latence sur son trajet vers le Master sont contournés. Cela ne change que ce que vous entendez : un insert garde tous ses effets quand la prise est captée après eux, par exemple avec `Après les effets`. Les effets reviennent quand l'insert est désarmé.

`Aligner les enregistrements sur la latence audio` (FL Studio : compensation de latence) se trouve dans le même menu `Enregistrement sur disque` et est activé par défaut, comme dans FL Studio. Il décale chaque prise vers l'arrière de l'aller-retour du périphérique audio, de la valeur `Ajustement fin (échantillons)` des réglages audio et de la compensation de délai des plugins. Désactivez-le pour garder les prises là où elles ont été enregistrées.

`Outils › Annuler l'enregistrement` jette ce que la passe d'enregistrement en cours a écrit (ses notes, son automation et ses prises audio) et désactive l'enregistrement. La lecture continue et les inserts armés restent armés.

## Enregistrer dans les emplacements de clips

Dans la [disposition par lancement de clips](/wiki/layouts/), les prises peuvent aller dans la grille de clips au lieu de la Playlist, comme dans Ableton Live.

- Armez une piste avec son bouton d'armement dans le mixer Session. Ses emplacements vides affichent alors un bouton d'enregistrement rond à la place du carré d'arrêt. Cliquez sur l'un d'eux pour enregistrer dans cet emplacement.
- `Enregistrement de session`, sous la grille, enregistre les pistes armées dans la scène sélectionnée. Pendant que leurs clips jouent, les nouvelles notes y sont ajoutées (overdub).
- `Durée d'enregistrement fixe`, dans le menu d'un emplacement vide, termine un enregistrement dans un emplacement après 1 mesure ou plus, et le clip continue de jouer. `Désactivé` enregistre jusqu'à ce que vous arrêtiez.

## Enregistrement en boucle et prises

Avec `Enregistrement en boucle` activé, l'enregistrement boucle sur la région de boucle en mode Song, ou sur le pattern en mode Pattern. Désactivé, l'enregistrement continue tout droit.

Chaque passage d'un enregistrement audio en boucle atterrit sur la piste de Playlist libre suivante, et les pistes forment un groupe. Deux options du menu `Enregistrement sur disque` du Mixer en décident, toutes deux actives par défaut comme dans FL Studio : `Grouper les prises enregistrées en boucle` met les passages suivants dans le groupe du premier, et `Nommer automatiquement les pistes de la playlist` leur donne le nom et la couleur de la piste du premier passage. Elles s'appliquent tant que `Créer automatiquement un clip audio` est actif. `Mélanger les notes enregistrées` décide de ce qui joue après l'arrêt : désactivé coupe le son de chaque passage, activé les joue tous. Faites un clic droit sur une piste du groupe et choisissez `Créer un comp avec ces prises` pour construire une seule prise à partir des passages. `Après l'enregistrement en boucle, seul le dernier passage est lu` dans les options d'enregistrement revient à une seule piste.

## Clic et décompte

### Le métronome

Le bouton de métronome dans la barre d'outils (ou `Ctrl+M`) fait un clic à chaque temps pendant que le morceau joue. Le premier temps de chaque mesure sonne deux demi-tons plus haut.

Faites un clic droit sur le bouton pour choisir le son : `Charley`, `Tic`, `Bip`, `Cowbell` ou `Impulsion`. Si FL Studio est installé, ses propres samples de clic sont utilisés ; sinon LYNX SHARE joue des sons de même durée et de même niveau. Le volume se règle dans `Options › Volume du métronome`. Le clic ne fait jamais partie d'un export ni d'un bounce.

Pour envoyer le clic uniquement au casque, ou par un autre insert, ouvrez `Options › Réglages audio...` et réglez `Piste du métronome` dans la section Mixer. `---` correspond au Master.

Dans la disposition par lancement de clips, le même menu propose aussi `Activer seulement pendant l'enregistrement`.

Il n'y a pas encore d'accent par temps ni de subdivisions.

### Le décompte

Un décompte vous donne des mesures de clic avant le début de l'enregistrement, pour sentir le tempo.

1. Cliquez sur le bouton de décompte, ou faites un clic droit dessus, et choisissez `1 mesure`, `2 mesures` ou `4 mesures` (ou `Désactivé`). `Ctrl+P` alterne entre désactivé et la dernière durée choisie.
2. Appuyez sur Enregistrer, puis sur Lecture.
3. Le clic joue pendant le décompte même si le métronome est désactivé, puis l'enregistrement démarre exactement sur la mesure suivante. Un décompte d'1 mesure à 120 BPM en 4/4 fait quatre clics et 2 secondes.

La durée du décompte est exacte à l'échantillon près, et la prise est placée exactement, donc l'audio enregistré tombe sur la grille.

### Le rattrapage du décompte : jouer un peu trop tôt

On démarre souvent un poil trop tôt. Avec le rattrapage activé, une note jouée juste avant le premier temps est ramenée sur le premier temps, au lieu de tomber avant le début du morceau. Les notes jouées pendant le décompte ne sont pas jetées.

Faites un clic droit sur le bouton d'enregistrement et ouvrez `Les notes jouées juste avant le début vont sur le début` :

| Choix | Une note jouée jusqu'à cette durée avant le début est ramenée sur celui-ci |
|---|---|
| `Désactivé (garder leur temps réel)` | rien ne bouge |
| `Triple croche (1/32)` | une triple croche |
| `Double croche (1/16)` | une double croche (par défaut) |
| `Croche (1/8)` | une croche |
| `Noire (1/4)` | une noire |

Les notes plus anciennes gardent leur vraie place. En mode Song, une note jouée avant le début du morceau est abandonnée. En mode Pattern, une note plus ancienne prend sa place dans la boucle du pattern, comme si le pattern avait joué avant. Une note que vous maintenez au-delà du début se termine à la fin de la boucle. Le rattrapage ne s'applique qu'aux notes, pas à l'audio.

## S'entendre pendant l'enregistrement

Le monitoring consiste à entendre l'entrée (votre microphone ou votre guitare) dans les enceintes ou le casque pendant que vous jouez. Utilisez un casque, sinon le microphone entendra les enceintes.

### Choisir quand vous l'entendez

Chaque insert du mixer a un réglage de monitoring. Faites un clic droit sur la zone d'entrée de l'insert dans le [Mixer](/wiki/mixer/) et regardez sous `Monitoring de l'entrée externe` :

| Mode | Vous entendez l'entrée |
|---|---|
| `Désactivé` | jamais |
| `Si armé` | tant que l'insert est armé. C'est le réglage par défaut des nouveaux inserts |
| `Auto (si armé, pas pendant la lecture)` | quand l'insert est armé et que vous enregistrez ou êtes à l'arrêt, mais pas pendant que le morceau joue sans enregistrer |
| `Actif` | toujours |

La commande `Écoute de l'entrée activée/désactivée (piste de mixeur sélectionnée)` fait passer l'insert sélectionné entre `Actif` et son mode précédent. Elle n'a pas de touche par défaut ; assignez-en une dans les [Raccourcis](/wiki/shortcuts/) ou lancez-la depuis la palette de commandes. Une infobulle indique le nouveau mode. Les projets enregistrés avant que `Si armé` ne devienne le réglage par défaut gardent leur réglage `Auto`.

Si le Master a une entrée et qu'un insert a les mêmes canaux, vous entendriez l'entrée deux fois. LYNX SHARE vous prévient quand vous réalisez cette configuration.

### Garder un délai faible

Ce que vous entendez est l'entrée après son passage dans les effets de l'insert. Les effets qui ont besoin de temps pour travailler (certains compresseurs, EQ à phase linéaire, plugins à anticipation) ajoutent un délai. Chanter avec ce délai est difficile.

Activez `Faible latence à l'enregistrement (contourne les effets qui ajoutent de la latence sur les inserts armés ou monitorés)`. Il se trouve dans le menu du clic droit du bouton d'enregistrement et dans le menu d'insert du Mixer sous `Enregistrement sur disque`. Il est désactivé par défaut. Quand il est activé :

- Un insert armé, ou dont le monitoring est sur `Actif`, saute les effets qui ajoutent de la latence, ce qui fait que vous entendez votre entrée presque sans délai.
- Un effet sauté affiche un voyant ambre. Survolez-le et l'infobulle indique combien de millisecondes il ajoute.
- Les effets reviennent quand vous désarmez l'insert.

Cela change ce que vous entendez, pas ce qui est enregistré. Si la prise est captée après les effets (par exemple `Après les effets`), la prise les contient toujours.

Réduisez aussi la taille du buffer dans `Options › Réglages audio...` autant que votre ordinateur le permet ; voir [Configuration audio](/wiki/audio-setup/). Le réglage de faible latence de LYNX SHARE est un réglage global unique, pas un indicateur par piste comme dans FL Studio.

## Punch et enregistrement en boucle

### Punch in et out : corriger une phrase

Le punch vous permet de remplacer une partie d'une prise sans toucher au reste. Jouez à travers le morceau, et seul l'audio à l'intérieur d'une région est conservé.

1. Réglez la région de boucle dans la [Playlist](/wiki/playlist/) sur la partie à refaire.
2. Dans le menu du clic droit du bouton d'enregistrement, activez `Audio : punch in/out sur la région de boucle (la traverse en lecture, ne garde que la région)`. Le bouton de punch de la barre d'outils fait la même chose.
3. Facultatif : réglez `Audio : pre-roll (joue avant le punch-in ou la position de départ)` et `Audio : post-roll (joue après le punch-out, puis s'arrête)` sur Off, 1, 2 ou 4 mesures. Le pre-roll vous permet d'entendre la musique avant d'entrer.
4. Armez un insert, puis appuyez sur Enregistrer et Lecture.

Le morceau joue jusqu'à la région. Le clip audio obtenu correspond exactement à la région, pas un échantillon de plus, et l'enregistrement s'arrête tout seul après le post-roll.

Les points de punch sont les extrémités de la région de boucle ; il n'y a pas encore de marqueurs de punch séparés.

Le punch et l'enregistrement en boucle fonctionnent ensemble : faites un punch sur la région de boucle et activez `Enregistrement en boucle` pour avoir plusieurs essais sur une phrase ; voir [Enregistrement en boucle et prises](#loop-recording-and-takes). Le commutateur `Décompte` s'applique aussi ; voir [Clic et décompte](#click-and-count-in).

## Récupérer ce que vous venez de jouer

Vous improvisez au clavier, vous jouez quelque chose de génial, et vous réalisez que l'enregistrement était désactivé. `Capturer le MIDI` le récupère. LYNX SHARE garde les notes que vous jouez, elles ne sont donc pas perdues.

Lancez-le depuis l'entrée `Capturer le MIDI : les notes jouées sans enregistrer vont dans le pattern` du menu du clic droit du bouton d'enregistrement, ou appuyez sur `Ctrl+Shift+Alt+R`. Cela fonctionne avec un clavier MIDI, le clavier de saisie et le clavier tactile.

### Où vont les notes

| Disposition | Les notes vont dans |
|---|---|
| Modes Pattern et Song | le pattern actuel, là où vous les avez jouées |
| [Disposition par lancement de clips](/wiki/layouts/) avec la grille de clips affichée | la piste armée (ou la piste sélectionnée de la grille si aucune n'est armée). Si cette piste joue un clip, les notes y sont ajoutées. Sinon un nouveau clip démarre dans l'emplacement de la scène sélectionnée et se lance aussitôt |

Une infobulle indique combien de notes ont été capturées, ou `nothing to capture (play some notes first, without recording)`. Un seul `Ctrl+Z` annule toute la capture.

### Le tempo dans la grille de clips

Si le transport est à l'arrêt quand vous capturez dans la grille de clips, LYNX SHARE lit le tempo dans la phrase que vous avez jouée, comme le fait Ableton Live. Il faut au moins trois notes ; avec moins, le tempo du projet reste. Dans les modes Pattern et Song, le tempo n'est jamais modifié.

### À savoir

- `Capturer l'automation` (dans le même menu) fait la même chose pour les mouvements de boutons et de faders que vous venez de faire : ils deviennent de l'automation.

## Assembler la meilleure prise

Le comping consiste à construire une bonne interprétation à partir de plusieurs prises. Chantez un couplet quatre fois, puis gardez la meilleure ligne de chaque passage. LYNX SHARE le fait avec des lanes de prises, et le résultat est une piste audio ordinaire.

### Mettre les prises sur des lanes

Enregistrez avec `Enregistrement en boucle` activé (voir [Enregistrement en boucle et prises](#loop-recording-and-takes)). Chaque passage atterrit sur sa propre piste de Playlist, et les pistes forment un groupe. Faites un clic droit sur l'une d'elles et choisissez `Créer un comp avec ces prises`.

Une nouvelle piste de comp apparaît au-dessus du groupe. Elle joue d'abord le dernier passage. Les pistes du groupe deviennent des lanes de prises, nommées par exemple `Vocal (take 1)`, `Vocal (take 2)`, et elles sont muettes : seule la piste de comp joue. La commande est grisée quand le groupe n'a pas d'audio ou a déjà un comp.

### Choisir des morceaux : deux façons

Utilisez celle qui vous convient le mieux. Les deux font la même chose.

- **Balayer.** Glissez sur le corps d'un clip d'une lane de prise, sur la partie que vous aimez. La plage est affichée pendant le glissement, et elle va sur la piste de comp quand vous relâchez. Maintenez `Alt` pour glisser sans magnétisme. Les bords du clip et `Ctrl` gardent leurs rôles habituels (redimensionner, copier).
- **Sélectionner, puis envoyer.** Faites une sélection de temps dans la Playlist, faites un clic droit sur la lane de prise et choisissez `Envoyer la sélection temporelle vers le comp`. Le temps sélectionné va dans le comp, quel que soit le clip de lane sur lequel vous cliquez.

Balayer une partie d'une lane où cette prise n'a pas de clip audio efface le comp à cet endroit. Chaque balayage est une étape d'annulation, donc `Ctrl+Z` annule un mauvais choix.

### Raccords sans clic

À l'endroit où le comp passe d'une prise à l'autre, les deux morceaux se chevauchent sur 5 ms avec un fondu enchaîné à puissance égale (les deux gains suivent un sinus et un cosinus), donc il n'y a pas de clic. Si une prise n'a pas d'audio après la coupure, le fondu est raccourci pour s'y adapter.

### Écouter une seule prise

Chaque lane de prise a un petit bouton d'écoute à gauche de sa rangée de piste. Cliquez dessus et cette lane joue à la place du comp. Cliquez de nouveau pour revenir. Une seule lane est écoutée à la fois, et rien n'est enregistré par cela.

### Terminer

Quand vous êtes satisfait, faites un clic droit sur une piste du groupe et choisissez `Aplatir le comp (garde ce qui joue, retire les pistes de prises)`. La piste de comp garde ses clips et les lanes disparaissent. Jusque-là, vous pouvez changer d'avis.

Les morceaux du comp sont de simples clips audio, ils s'enregistrent donc dans `.lynx` et `.flp` comme n'importe quel autre clip. Réécrire les lanes de prises vers `.als` n'est pas encore fait, donc un set exporté ne contient le comp que sous forme de clips.

## Où les enregistrements sont sauvegardés

- Un projet enregistré garde ses prises dans `Audio/Recorded`, à côté du fichier de projet.
- Un projet non enregistré enregistre dans `LYNX/Recordings` de votre dossier Musique.
- Les prises sont des fichiers WAV à la fréquence d'échantillonnage du périphérique audio, en 16 bits, 24 bits ou 32 bits flottant. Le format (`Format de fichier`) et les noms des prises se règlent sous `Enregistrement` dans `Options › Réglages audio...`.
- `Ouvrir le dossier des enregistrements` se trouve dans le menu du clic droit du bouton d'enregistrement. `Fichier › Supprimer les enregistrements inutilisés et enregistrer...` supprime les prises que le projet n'utilise plus.

## À savoir

- Un insert armé sans entrée n'enregistre rien. LYNX SHARE vous le dit et vous renvoie vers la zone d'entrée.
- L'enregistrement refuse de démarrer quand le disque a moins de 30 secondes de place, et prévient en dessous de 10 minutes.
- `Options › Enregistrer l'audio de l'entrée` enregistre les deux premiers canaux d'entrée dans un nouvel insert quand rien n'est armé.
- Sous macOS, le système demande l'accès au microphone la première fois que vous enregistrez.
- Si LYNX SHARE se ferme pendant un enregistrement, le démarrage suivant propose de placer les prises récupérées dans la Playlist.

## Voir aussi

- [Configuration audio](/wiki/audio-setup/)
- [Mixer](/wiki/mixer/)
- [Automation](/wiki/automation/)
- [Contrôleurs MIDI](/wiki/midi-controllers/)
- [Dépannage](/wiki/troubleshooting/)
- [Jouer un synthé matériel](/wiki/hardware-synth/)
- [Conseils de performance](/wiki/performance-tips/)
