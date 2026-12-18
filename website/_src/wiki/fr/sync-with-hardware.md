---
source: db58a76a31
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
La synchro garde deux machines sur le même tempo et au même endroit du morceau. LYNX SHARE peut être le meneur (il envoie) ou le suiveur (il reçoit une horloge). Les deux se trouvent sur la page MIDI : `Options › Réglages MIDI...` ou `F10`.

## Être le meneur : envoyer la synchro

1. Sous `Périphériques de sortie`, trouvez votre appareil. Cliquez sur `Actualiser la liste des périphériques` s'il manque.
2. Cochez `Envoyer la synchro maître`.
3. Choisissez ce qu'il faut envoyer dans la liste à côté :

| Choix | Ce qu'il envoie |
|---|---|
| `MIDI clock` | 24 impulsions par noire, avec Start, Continue, Stop et Song Position Pointer. Idéal pour les boîtes à rythmes, les séquenceurs et le matériel modulaire |
| `MTC 24 fps`, `MTC 25 fps` | MIDI Time Code à la cadence cinéma ou PAL |
| `MTC 30 fps (non-drop)`, `MTC 30 fps (drop)` | MTC à 30 images par seconde |
| `MTC 29.97 fps (non-drop)`, `MTC 29.97 fps (drop)` | MTC à la cadence NTSC |

Le MTC envoie le temps du morceau sous forme de quarts d'image, plus une image complète quand la position saute. Utilisez-le avec les enregistreurs de type bande et les logiciels vidéo. Utilisez `MIDI clock` pour tout ce qui travaille à un tempo.

4. Appuyez sur lecture. L'autre appareil démarre avec LYNX SHARE.

`Décalage (ms)` décale la synchro de -1000 à 1000 ms. Une valeur positive l'envoie plus tard, une valeur négative plus tôt. Utilisez-le quand le matériel est en retard. Chaque sortie a son propre décalage.

`Envoyer all notes off` envoie un message all notes off à l'appareil quand LYNX SHARE démarre et après un export. Quand vous sautez à un nouvel endroit avec `Réinitialiser les plugins au transport` activé, il envoie aussi all notes off sur chaque canal MIDI (CC 123), pour qu'aucune note ne reste coincée.

## Être le suiveur : horloge externe

Sous `Synchro externe`, choisissez une entrée dans `Synchro sur clock externe`. L'entrée est activée pour vous sous `Périphériques d'entrée`.

LYNX SHARE suit alors le tempo de l'horloge, ainsi que Start, Continue, Stop et Song Position Pointer. Il fait la moyenne du tempo sur quelques temps pour ne pas sauter à chaque petit tremblement de timing, et il ignore les changements inférieurs à 0,1 BPM. S'il s'éloigne du temps, il revient par un petit changement de vitesse. Un grand écart le fait sauter au bon endroit.

`Décalage de la synchro externe (millisecondes)` fait jouer LYNX SHARE plus tard avec une valeur positive et plus tôt avec une valeur négative. La ligne en dessous indique l'état : `Pas de clock`, `Prêt, pas de clock`, `Receiving clock ... BPM`, `Running: beat ..., ... BPM` ou `Clock trop rapide !`.

## Bon à savoir

- LYNX SHARE suit aussi le MIDI Time Code sur la même entrée quand aucune horloge MIDI n'arrive : il démarre à la position du timecode, joue au tempo propre du projet (le MTC n'a pas de tempo), reste à moins de deux images et s'arrête quand le timecode s'arrête. La ligne en dessous affiche alors "Suit le MIDI Time Code" et la position.
- Un tempo réglé par l'horloge ne redimensionne pas les clips audio. Réglez le tempo final dans le projet si vous avez besoin que l'audio corresponde.
- Vous pouvez envoyer la synchro et aussi jouer des notes vers un synthé matériel. Voir [Jouer un synthé matériel](/wiki/hardware-synth/).

## Voir aussi

- [Contrôleurs MIDI](/wiki/midi-controllers/)
- [Jouer un synthé matériel](/wiki/hardware-synth/)
- [Configuration audio](/wiki/audio-setup/)
