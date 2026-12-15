---
source: 98b33eb98a
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![Le Mixer](/assets/img/mixer.webp)

Chaque canal passe par un insert du Mixer (une piste du Mixer, aussi appelée insert). Les pistes de la Playlist ne sont pas des pistes du Mixer : elles ne contiennent que des clips, et un clip joue à travers les inserts de ses canaux où qu'il se trouve, donc la piste 1 de la Playlist n'est pas l'insert 1. Chaque insert a un fader, un pan, un bouton Muet et un solo, un vumètre de crête, jusqu'à 25 emplacements d'effets avec chacun un taux dry/wet, et un EQ intégré. Tous les inserts finissent dans le Master, sauf si vous les routez ailleurs. Appuyez sur `F9` pour afficher ou masquer le Mixer.

Un projet peut avoir jusqu'à 500 inserts. Le Mixer a une bande d'ajout pour en créer un nouveau. La liste dans la barre de titre du Mixer choisit l'une des huit dispositions de bandes, de `Compacte` à `Très grand`.

## Mettre un effet sur un canal

1. Dans le [Channel Rack](/wiki/channel-rack/), sélectionnez le canal et appuyez sur `Ctrl+L`. Le canal va sur un insert libre, qui prend son nom et sa couleur.
2. Appuyez sur `F9` pour afficher le Mixer et cliquez sur la bande de cet insert.
3. Dans le panneau d'effets, cliquez sur un emplacement vide et choisissez un effet.
4. Cliquez sur le nom de l'emplacement pour afficher ou masquer la fenêtre de l'effet.
5. Cliquez sur le voyant de l'emplacement pour contourner l'effet et comparer.

## Envoyer un canal vers un insert

Dans le Channel Rack, faites glisser la case de routage du canal (ou utilisez la molette dessus) pour choisir le numéro d'insert. Un double-clic sur la case affiche cet insert dans le Mixer.

`Ctrl+L` dans le Channel Rack agit sur plusieurs canaux sélectionnés à la fois. Chacun va sur son propre insert libre.

Quand le Mixer a le focus, `Ctrl+L` (`Router les canaux sélectionnés vers cette piste`) envoie les canaux sélectionnés vers l'insert sélectionné, et `Ctrl+Shift+L` (`Router les canaux sélectionnés à partir de cette piste`) les envoie vers des inserts consécutifs à partir de celui-ci.

Pour associer les pistes de la Playlist aux inserts, `Lier les pistes de la Playlist aux pistes du Mixer` dans le menu de la Playlist lie la piste 1 à l'insert 1, la piste 2 à l'insert 2 et ainsi de suite, pour le projet actuel. Pointer l'en-tête d'une piste de la Playlist indique où ses clips sont entendus (`Indications de routage (LYNX)` dans Settings › LYNX extras).

## Sélectionner et déplacer des inserts

- Cliquez sur une bande pour la sélectionner.
- `Ctrl`+clic, ou glisser sur plusieurs bandes, sélectionne une plage. `Ctrl+Shift`+clic en ajoute ou en retire une.
- Faites glisser une bande latéralement, ou appuyez sur `Alt+Left` et `Alt+Right`, pour déplacer les inserts sélectionnés.
- Faites un clic droit sur une bande pour le menu de l'insert. `F2` renomme et colore l'insert sélectionné.
- `Del`, ou `Delete` dans le menu de l'insert, supprime les inserts sélectionnés. LYNX SHARE demande d'abord confirmation. Cochez `Mémoriser mon choix` pour ne plus avoir la question.

Déplacer, insérer ou supprimer des inserts garde les envois, les sidechains et l'automation sur leur insert.

La section `Mixer` du menu de l'insert et `Options › Mixer` ont deux commandes de plus. `Ranger les inserts comme la Playlist` place en tête les inserts liés à des pistes de la Playlist, dans l'ordre de la Playlist. Avec `Garder les liens vers les inserts supprimés, grisés (LYNX)` activé, les sends qui allaient vers un insert supprimé restent, grisés, pour que vous puissiez les reconnecter.

## Loi de panoramique

Le potard de pan d'un insert suit la loi de panoramique de FL Studio. Le projet garde ce choix dans `Options › Réglages du projet (tempo, signature rythmique)...`, sous `Loi de panoramique`. Les nouveaux projets démarrent sur `Circulaire`. Un projet importé de FL Studio garde la loi avec laquelle il a été enregistré.

| Loi | Centre | Panoramiqué d'un côté |
|---|---|---|
| `Circulaire` | Les deux côtés à 0 dB | Le côté vers lequel vous panotez monte, jusqu'à +3 dB au bord. L'autre côté baisse et est silencieux au bord |
| `Triangulaire` | Les deux côtés à 0 dB | Le côté le plus fort reste à 0 dB, l'autre baisse en ligne droite jusqu'au silence |

Quelques valeurs, pour un son mono panoramiqué à droite :

| Potard | `Circulaire` gauche / droite | `Triangulaire` gauche / droite |
|---|---|---|
| Centre | 0 dB / 0 dB | 0 dB / 0 dB |
| 50 % à droite | -5,3 dB / +2,3 dB | -6,0 dB / 0 dB |
| 100 % à droite | silence / +3,0 dB | silence / 0 dB |

La loi est utilisée par les inserts du Mixer et par les canaux Sampler. Elle règle aussi le pan des canaux qui hébergent des plugins dans les projets aux niveaux de FL. Pour ceux-ci, le pan bouge par pas de 1/64, comme dans FL Studio.

LYNX SHARE n'a que les deux lois de FL Studio. Il n'y a pas encore de liste d'autres lois (-2,5 dB, -4,5 dB, -6 dB) ni de mode de pan par piste. Si un mix sonne plus fort sur les côtés que prévu, essayez `Triangulaire`.

Voir [Bases du mixage](/learn/mixing-basics/) pour une présentation du pan pour débutants.

## Muet et solo

Cliquez sur le voyant Muet pour rendre un insert muet. Faites un clic droit ou `Ctrl`+clic dessus pour le solo. `S` met en solo les inserts sélectionnés, et `Alt+S` les met en solo avec les inserts qui les alimentent.

Un insert muet garde son vumètre actif. Dans les nouveaux projets et dans les projets FL Studio importés, il continue aussi de faire tourner ses effets, et seules sa sortie vers le Master et ses sends sont coupés. Pour qu'un insert muet cesse de traiter le son, activez `Les inserts coupés ne traitent rien (LYNX, économise le CPU ; ce projet)` dans la section `Mixer` du menu de l'insert ou dans `Options › Mixer`. Son vumètre s'arrête alors et ses effets repartent de zéro quand vous le réactivez.

## Effets

Le panneau d'effets montre les emplacements de l'insert sélectionné, dix lignes à la fois ; la liste défile quand l'insert en a plus. L'onglet `+` sous la liste ajoute un emplacement, un par clic, jusqu'à 25.

- Faites glisser un emplacement, ou utilisez la molette dessus, pour le monter ou le descendre.
- Faites un clic droit sur un emplacement pour ses options (remplacer, déplacer, supprimer).
- `Supprimer...` dans le menu d'un emplacement, ou `Del` tant que le menu est ouvert, demande confirmation avant de supprimer le plugin, comme dans FL Studio. Avec `Mémoriser mon choix` coché, il ne demande plus, et `Gérer les messages` dans les réglages généraux fait revenir la question.
- `Grouper dans un rack d'effets audio` dans le menu de l'emplacement place l'effet dans un nouveau rack, et `Tout grouper dans un rack d'effets audio` le fait pour toute la chaîne. `Dégrouper` remet dans les emplacements les effets d'un rack à une seule chaîne.
- L'interrupteur dans l'en-tête du panneau active ou désactive tous les effets de l'insert. La prise de la rangée d'icônes sous chaque bande fait de même, comme dans FL Studio ; un clic droit dessus ouvre les éditeurs d'effets de l'insert.
- Vous pouvez faire glisser un effet depuis la Plugin database du [Browser](/wiki/browser/) sur un insert ou un emplacement d'effet.
- Pour copier un effet sur un autre insert, faites glisser `Enregistrer le preset sous...` du menu de l'emplacement sur la bande de cet insert (la copie va dans son premier emplacement libre) ou sur un emplacement du panneau d'effets (elle remplace ce qui s'y trouve). La copie garde les réglages actuels du plugin. Avec `Glisser un slot d'effet sur un autre insert pour le copier (LYNX)` activé, comme c'est le cas par défaut, vous pouvez aussi faire glisser le nom de l'emplacement hors du panneau sur une bande.
- Pour copier un insert entier, faites glisser `Enregistrer l'état de la piste du Mixer sous...` du sous-menu `Fichier` du menu de l'insert sur une autre bande. Cet insert reçoit les mêmes effets, le même niveau, pan, EQ, nom et couleur, et garde son propre routage.
- `Voix claire`, dans le menu de l'insert, place sur l'insert une chaîne de nettoyage vocal toute prête.

## Edison dans un emplacement

Edison, l'éditeur et enregistreur audio, peut se placer dans n'importe quel emplacement d'effet, plusieurs par insert. Sa fenêtre est l'éditeur audio avec une rangée de commandes d'enregistrement.

- `Ouvrir l'éditeur audio` (`Ctrl+E`), dans le menu de l'insert, charge Edison dans le premier emplacement libre de l'insert et l'ouvre. `Ouvrir l'éditeur audio et enregistrer` (`Shift+E`) le charge prêt à enregistrer quand le morceau est lu.
- Les modes d'enregistrement sont `Actuel`, `Sur entrée` (par défaut : il attend que l'entrée dépasse un seuil), `Entrée` et `À la lecture`. `Ajouter à la fin` place un nouvel enregistrement après l'audio déjà présent. La durée maximale d'enregistrement est `Sans limite` ou 1, 3, 5, 10, 30 ou 60 minutes : un nouvel emplacement démarre à 30, `Ouvrir l'éditeur audio et enregistrer` règle 5.
- `Sync` lit l'audio d'Edison au temps du morceau pendant la lecture du morceau.
- Edison continue d'enregistrer après la fermeture de sa fenêtre.
- `Outils › Macros › Retirer toutes les instances d'Edison` vide tous les emplacements Edison du projet, après une question.
- Les emplacements Edison des projets FL Studio (.flp) s'ouvrent avec leur audio.

## EQ de l'insert

Chaque insert a son propre EQ. Faites glisser une bande pour régler sa fréquence et son niveau, utilisez la molette pour la largeur, et double-cliquez sur une bande pour la remettre à 0 dB. Faites un clic droit sur le titre de l'EQ pour le contourner. Si vous voulez un Mixer sans EQ intégré, les nouveaux projets peuvent être réglés pour démarrer avec un mixeur vierge.

## Routage, envois et sidechain

![Le Mixer avec l'insert Kick sélectionné, ses envois dessinés en câbles sous les bandes et le panneau d'effets à droite](/assets/img/wiki/mixer-sends.webp)

Sélectionnez l'insert que vous voulez router. Chaque autre bande a alors un interrupteur de routage :

- Cliquez sur l'interrupteur d'une autre bande pour y envoyer l'insert sélectionné. Glisser après l'activation règle le niveau d'envoi.
- `Ctrl`+clic route vers cet insert uniquement.
- `Shift`+clic crée un envoi sidechain. `Ctrl+Shift`+clic le crée en sidechain seul.
- Le clic droit ouvre les mêmes choix sous forme de menu.
- Pour un send pré-fader, faites un clic droit sur l'interrupteur de routage ou sur le potard de niveau du send et cochez `Send pré-fader (le fader de cette piste ne le modifie pas)`. Le send est alors marqué `PRÉ`.

Les effets avec une entrée latérale, comme un compresseur, ont un sélecteur `Sidechain depuis` qui liste les inserts à écouter. En choisir un crée le routage pour vous.

## Groupes et faders VCA

Les groupes du Mixer se replient avec leur chevron (ou `Alt`+clic pour tous les groupes). Un fader VCA déplace le niveau de ses inserts membres, qui gardent leurs propres faders. Créez-en un depuis le menu de l'insert : sous Groupe, choisissez `VCA › Nouveau VCA avec la sélection`.

## Marge et dépassements

Le Mixer calcule en virgule flottante 32 bits, donc une piste ou le Master peut dépasser 0 dB puis redescendre plus tard sans dommage. Le plafond est à la sortie : la carte son et les exports WAV, FLAC, AIFF, MP3, OGG et M4A 16 ou 24 bits ramènent exactement à la pleine échelle chaque échantillon qui la dépasse. LYNX SHARE n'a pas de soft clipper caché sur le Master, donc les dépassements qui atteignent la sortie sonnent durs, et le vumètre du Master passe au rouge quand ils se produisent. Un WAV 32 bits flottant garde les dépassements. Pour rester propre, gardez quelques dB de marge sur le Master : baissez les faders des pistes, ou terminez la chaîne du Master par un limiteur.

## Enregistrement

Chaque insert a un bouton d'armement d'enregistrement : le point de la rangée d'icônes sous sa bande, et le bouton à côté de la liste d'entrée du panneau d'effets. Avec un insert armé, Rec et Play enregistrent son entrée audio dans un clip de Playlist. Un insert armé sans entrée enregistre l'audio routé vers lui, à la position choisie dans le menu de la liste d'entrée (`Après l'EQ` par défaut), ce qui permet de faire le bounce d'un insert tout en l'écoutant. `Shift+R` arme l'insert sélectionné et lance l'enregistrement en une seule étape. Voir [Enregistrement](/wiki/recording/).

Quand vous choisissez une entrée externe pour un insert qui enregistre aussi d'autres audios, LYNX SHARE demande s'il faut le passer sur `Entrée externe seule`, pour que la prise ne contienne que l'entrée. `Mixer › Enregistrement sur disque › Aligner les enregistrements sur la latence audio`, dans le menu de l'insert, est activé par défaut. Désactivé, les prises enregistrées sont placées sans aucune compensation de latence.

## Touches

`Ctrl+L` et `Ctrl+Shift+L` n'ont ce sens que lorsque le Mixer a le focus.

| Commande | Touche | Ce qu'elle fait |
|---|---|---|
| Lier des canaux | `Ctrl+L` | Lie les canaux sélectionnés à l'insert sélectionné |
| Lier à des inserts consécutifs | `Ctrl+Shift+L` | Lie les canaux sélectionnés à des inserts à partir de celui qui est sélectionné |
| Déplacer des inserts | `Alt+Left` / `Alt+Right` | Déplace les inserts sélectionnés |
| Renommer et colorer | `F2` | Renomme et colore l'insert sélectionné |
| Solo | `S` | Met en solo les inserts sélectionnés |
| Solo avec les sources | `Alt+S` | Met en solo les inserts sélectionnés et les inserts qui les alimentent |
| Supprimer des inserts | `Del` | Supprime les inserts sélectionnés, après confirmation |
| Armer et enregistrer | `Shift+R` | Arme l'insert sélectionné et lance l'enregistrement |
| Ouvrir l'éditeur audio | `Ctrl+E` | Charge Edison dans le premier emplacement libre de l'insert et l'ouvre |
| Ouvrir l'éditeur audio et enregistrer | `Shift+E` | Pareil, prêt à enregistrer quand le morceau est lu |

## Bon à savoir

- `Mesure de sonie à côté du Master (LYNX)`, dans `Options › Mixer`, affiche la sonie à court terme et intégrée (LUFS) et le true peak de la sortie du Master, avec un bouton `Réinitialiser`.
- `Compenser aussi les automations de fader et de routage (LYNX)`, sous `Compensation de latence des plugins` dans le menu de l'insert, est activé dans les nouveaux projets. C'est un réglage du projet entier. Avec des plugins qui ajoutent de la latence, il joue l'automation des faders, panoramiques, envois et faders VCA aussi tard que l'audio sur lequel elle agit. FL Studio ne retarde que l'automation des boutons des plugins, donc le même projet sonne un peu différemment là-bas. Les projets venus de FL Studio et les projets plus anciens l'ont désactivé, et `Comme FL` ne le change pas.
- Un plugin instrument à plusieurs sorties peut jouer chaque sortie sur son propre insert. Voir [Plugins tiers](/wiki/plugins/).
- `Ctrl+L` ne fait pas la même chose dans le Channel Rack et dans le Mixer. Dans le Channel Rack, il choisit des inserts libres. Dans le Mixer, il utilise l'insert sélectionné.
- Les interrupteurs de routage apparaissent sur les autres bandes, pas sur celle qui est sélectionnée.
- La limite est de 500 inserts par projet et jusqu'à 25 emplacements d'effets par insert (10 par défaut dans FL Studio). Les fichiers `.flp` et `.flm` gardent les 10 emplacements de FL ; un export `.flp` liste les effets au-delà du 10e comme abandonnés.
- `Nombre de slots d'effet des nouvelles pistes du Mixer`, dans `Options › Réglages généraux`, fixe le nombre d'emplacements (de 1 à 25, 10 par défaut) des inserts que vous ajoutez.
- L'enregistrement d'Edison est conservé sous forme de fichier WAV dans le dossier du projet, et non dans le fichier du projet.
- Le Session mixer sous la grille de clips n'appartient qu'à la disposition Clip-launch. Il affiche les mêmes inserts que ce Mixer. Voir [Dispositions](/wiki/layouts/).

## Voir aussi

- [Channel Rack](/wiki/channel-rack/)
- [Enregistrement](/wiki/recording/)
- [Automation](/wiki/automation/)
- [Plugins tiers](/wiki/plugins/)
- [Instruments et effets](/instruments-and-effects/)
- [Indicateurs de sonie](/wiki/loudness-meters/)
- [Envoyer vers du matériel externe](/wiki/hardware-outputs/)
