---
source: 06619d7a27
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Deux extras de LYNX SHARE rendent l'application jouable sans souris ni clavier. Les deux sont désactivés jusqu'à ce que vous les activiez, et les deux peuvent être ignorés sans aucun coût.

## Écran tactile

Le mode tactile est fait pour les portables et les tablettes à écran tactile. Une souris continue de fonctionner comme avant.

1. Quand LYNX SHARE voit un doigt pour la première fois, il propose `Activer le mode tactile`. Vous pouvez aussi utiliser `Vue › Mode tactile` dans la disposition Simple, ou l'interrupteur dans `Options › Extras LYNX...`.
2. Utilisez vos doigts.

| Geste | Ce qu'il fait |
|---|---|
| Toucher | Un clic |
| Glisser | Un glissé de souris. Le doigt peut bouger d'environ 10 pixels et compter encore comme un toucher |
| Appui long (environ une demi-seconde) | Un clic droit à cet endroit : le menu de ce qui se trouve sous votre doigt. Fonctionne dans toutes les dispositions |
| Appui long sur un potard | Ouvre une fenêtre de valeur avec des boutons `-` et `+` |
| Deux doigts qui bougent ensemble | Fait défiler la timeline et l'éditeur |
| Pincer | Zoome la timeline et l'éditeur |

Dans la [disposition Simple](/wiki/simple-layout/), le mode tactile donne aussi aux commandes une taille adaptée au doigt (comme `Grandes commandes (taille tactile)` dans le menu `Vue`). Le défilement à deux doigts et le pincement ne fonctionnent que dans la disposition Simple. Dans les autres dispositions, vous avez le toucher, le glissé et l'appui long.

Pour jouer des notes avec un doigt, voir le clavier tactile dans [Contrôleurs MIDI](/wiki/midi-controllers/).

## Manette de jeu

Une manette de jeu pilote le transport et peut être liée à n'importe quelle commande. Elle fonctionne sous Windows avec les manettes de type Xbox. Sur les autres systèmes, la cocher affiche `Les manettes de jeu ne sont pas encore prises en charge sur ce système. Utilisez plutôt un contrôleur MIDI.`

1. Branchez la manette.
2. Ouvrez `Options › Réglages MIDI...` (`F10`) et cochez `Utiliser une manette de jeu`.
3. LYNX SHARE affiche `Manette de jeu connectée`. Il affiche `Manette de jeu déconnectée` quand vous la débranchez.

### La configuration par défaut

| Commande | Ce qu'elle fait |
|---|---|
| `A` | Lecture / arrêt |
| `B` | Enregistrement |
| `X` | Annuler |
| `Y` | Métronome |
| Croix directionnelle haut / bas | Piste précédente / piste suivante |
| Croix directionnelle gauche / droite | Une mesure en arrière / une mesure en avant |
| `LB` / `RB` | Pattern précédent / pattern suivant |
| `Début` | La fenêtre d'export |
| `Retour` (maintenu) | Affiche une image de toute la configuration |
| `LT` / `RT` | Le volume de la piste sélectionnée baisse / monte tant qu'ils sont maintenus, 12 dB par seconde à fond |
| Joystick gauche, gauche et droite | Le pan de la piste sélectionnée |
| Joystick droit | Libre : liez-le à n'importe quel potard |

### Lier un bouton ou un joystick à une commande

Chaque bouton et chaque joystick envoie aussi un contrôleur MIDI sur le canal 16. Les boutons envoient 127 quand on appuie et 0 quand on relâche. Les joysticks et les gâchettes envoient de 0 à 127, les joysticks étant centrés à 64.

1. Faites un clic droit sur un potard et choisissez `Lien rapide : bougez un bouton du contrôleur (LYNX)`.
2. Bougez le joystick ou appuyez sur le bouton de la manette.

La liaison fonctionne comme n'importe quelle autre [liaison de contrôleur MIDI](/wiki/midi-controllers/). Les contrôleurs utilisés sont 102 à 115 pour les 14 boutons, 20 et 21 pour les gâchettes et 116 à 119 pour les axes des joysticks.

## Voir aussi

- [Disposition Simple](/wiki/simple-layout/)
- [Contrôleurs MIDI](/wiki/midi-controllers/)
- [Réglages](/wiki/settings/)
