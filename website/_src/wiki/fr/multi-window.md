---
source: 635e7ab650
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
FL Studio ouvre un seul projet à la fois. LYNX SHARE peut en garder plusieurs ouverts côte à côte, par exemple pour copier une partie d'un ancien morceau dans un nouveau. Chaque projet a sa propre fenêtre.

## Ouvrir un deuxième projet

1. Choisissez `Fichier › Ouvrir dans une nouvelle fenêtre`.
2. Choisissez `Ouvrir...` pour un fichier, `Projet de démarrage` pour un projet neuf, ou l'un de vos projets récents.
3. Une deuxième fenêtre LYNX SHARE s'ouvre avec ce projet. La première reste telle quelle.

Chaque fenêtre est un programme séparé. Si l'une d'elles plante, les autres continuent de fonctionner. En fermer une ne ferme pas les autres.

## Passer d'une fenêtre à l'autre

Quand plus d'une fenêtre est ouverte, un menu `Fenêtre` apparaît avant `Aide`. Il liste les fenêtres ouvertes par nom de projet, avec `(this window)` sur la fenêtre actuelle. Cliquez sur un nom pour amener cette fenêtre au premier plan. Un projet qui joue par un appareil l'indique à côté de son nom.

`Ouvrir dans une nouvelle fenêtre...` est aussi dans ce menu.

## Une seule fenêtre joue

Un périphérique audio ne peut être utilisé que par un programme à la fois, donc une seule fenêtre joue. Dans les autres, une barre dit `<device> plays in another LYNX SHARE window (<project>): only one program can use this audio device at a time.`

Pour entendre un autre projet :

1. Cliquez sur `Faire jouer cette fenêtre` dans la barre, ou choisissez-la dans le menu `Fenêtre`.
2. La fenêtre qui jouait libère le périphérique, et celle-ci le prend.

Si l'autre fenêtre est en train d'enregistrer ou de calculer un rendu, elle refuse et une info-bulle le dit. Réessayez quand elle a fini. Quand la fenêtre qui jouait est fermée, la suivante qui veut le périphérique le prend.

## Copier entre les fenêtres

Le copier-coller passe par le presse-papiers du système, donc vous pouvez copier des notes, des clips ou des canaux dans une fenêtre et les coller dans l'autre.

## Bon à savoir

- N'ouvrez pas le même fichier de projet dans deux fenêtres. Les deux peuvent enregistrer, et le dernier enregistrement l'emporte.
- Double-cliquer sur un fichier `.lynx` dans votre gestionnaire de fichiers pendant que LYNX SHARE tourne ouvre une autre fenêtre sous Windows et Linux. Sous macOS, le fichier s'ouvre dans la fenêtre déjà en cours.

## Voir aussi

- [Configuration audio](/wiki/audio-setup/)
- [Installation](/wiki/install/)
- [Sessions en ligne](/wiki/online-sessions/)
