---
source: 47827f9132
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Le MPE (MIDI Polyphonic Expression) permet à chaque note d'avoir son propre bend, son propre slide et sa propre pression, comme le jouent un Seaboard, un Linnstrument ou un Push 3. C'est un ajout de LYNX SHARE : FL Studio n'a pas d'interrupteur MPE. LYNX SHARE fait correspondre le MPE aux propriétés de note que le Piano Roll a déjà.

## Ce que devient chaque geste

| Sur le contrôleur | Message MIDI | Propriété de la note | Où la voir |
|---|---|---|---|
| Glisser le doigt sur le côté ou courber la touche | Pitch bend sur le canal propre de la note | `Hauteur fine`, en cents | La zone de voie du Piano Roll : `Hauteur fine` |
| Glisser le doigt vers le haut et le bas (slide, timbre) | CC 74 | `Mod X` | La zone de voie : `Mod X` |
| Appuyer plus fort après le toucher | Pression de canal | `Mod Y` | La zone de voie : `Mod Y` |

Les échelles :

- Pitch bend : l'amplitude de bend du canal membre est de 48 demi-tons, la valeur par défaut de la spécification MPE. La hauteur fine contient de -120 à +120 cents, donc un bend large est coupé à 1,2 demi-ton.
- CC 74 : le milieu (64) donne un `Mod X` de 0,5, le centre. Les valeurs plus basses descendent vers 0, les plus hautes montent vers 1.
- Pression : aucune pression donne un `Mod Y` de 0,5, la pression maximale donne 1. Un `Mod Y` inférieur à 0,5 n'envoie aucune pression.

## L'activer

1. Ouvrez `Options › Réglages MIDI...` (`F10`).
2. Trouvez l'appareil. Dans la première liste, qui indique `Tout canal MIDI`, choisissez `Contrôleur MPE` (à la fin de la liste).
3. Dans la liste à côté, choisissez les canaux membres, de `Canal 2` à `Channels 2-16`. La zone basse du MPE utilise le canal MIDI 1 comme canal maître et les canaux de 2 à 16 comme une note chacun.
4. Jouez. Sélectionnez dans le [Channel Rack](/wiki/channel-rack/) un canal avec un instrument qui suit les valeurs.

Le Sampler et le synthé intégré de LYNX SHARE suivent la hauteur fine, `Mod X` et `Mod Y`. Un plugin tiers reçoit le MPE quand `MPE` est activé sous `MIDI` dans les `Réglages du wrapper` de la fenêtre du plugin. Chaque note part alors sur son propre canal MIDI, de 2 à 16, avec la hauteur fine comme pitch bend de ce canal, `Mod X` comme CC 74 et `Mod Y` comme pression. Les plugins qui lisent l'accord par note du VST3 reçoivent la hauteur de cette façon.

## Enregistrer et éditer

Les notes enregistrées gardent une valeur de chacune des trois par note. Elles s'affichent comme des notes normales dans le [Piano Roll](/wiki/piano-roll/), et la zone de voie les édite.

Dans la vue de clip de la disposition par lancement de clips, l'onglet `MPE` montre les courbes de chaque note. Les sets Live avec expression par note s'ouvrent avec leurs courbes. L'onglet a des voies pour `Slide`, `Pression`, `Vélocité` et `Vélocité de relâchement`, choisies dans le menu `Afficher la piste :`. Dans une voie, cliquez sur la ligne pour ajouter un point, glissez un point pour le déplacer et double-cliquez dessus pour le supprimer. `B` est le Draw Mode : glissez pour dessiner la courbe. Les courbes couvrent le pitch bend, le slide et la pression.

## Limites

- Seule la zone basse est prise en charge.
- Le MPE va uniquement vers la hauteur fine, `Mod X` et `Mod Y`. Ce n'est pas un routage de modulation général par voix.
- Il n'a pas été comparé à une référence enregistrée d'un autre programme, ni essayé avec un vrai contrôleur MPE dans les propres tests de LYNX SHARE.

## Voir aussi

- [Contrôleurs MIDI](/wiki/midi-controllers/)
- [Piano Roll](/wiki/piano-roll/)
- [Dispositions](/wiki/layouts/)
