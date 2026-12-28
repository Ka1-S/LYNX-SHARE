---
source: 75dc973e74
review: machine-translated, native review due in 0.1.36 (round 193a)
---
Tout clavier MIDI ou contrôleur à pads fonctionne avec LYNX SHARE. Certains se configurent tout seuls. Les autres demandent quelques clics par bouton.

## 1. L'activer

1. Branchez le contrôleur et ouvrez `Options › Réglages MIDI...` (`F10`).
2. Cochez-le sous `Périphériques d'entrée`. S'il n'est pas dans la liste, cliquez sur `Actualiser la liste des périphériques`.
3. Jouez une touche. Le canal sélectionné dans le [Channel Rack](/wiki/channel-rack/) sonne.

Un contrôleur affiche souvent deux ports ou plus. Le premier transmet en général les touches et les pads. Un second, souvent avec `DAW`, `MCU` ou `MIDIIN2` dans son nom, transmet les boutons de transport, les faders et les lumières. Cochez les deux.

## 2. Voir s'il se configure tout seul

Regardez `Type de contrôleur` à côté de chaque port.

- Le nom d'un profil entre parenthèses : les boutons, faders, boutons rotatifs, pads et lumières sont configurés. Passez à l'étape 5.
- `Contrôleur générique` : votre contrôleur joue des notes. Liez ses autres commandes comme aux étapes 3 et 4.

Ceux-ci ont un profil. La plupart passent par un second port, et certains demandent un réglage sur l'appareil.

| Contrôleur | Que faire d'abord |
|---|---|
| Arturia MiniLab 3 | Activez son port `MiniLab 3 MCU` |
| Arturia KeyLab Essential mk3 | Dans le MIDI Control Center d'Arturia, réglez le mode DAW sur Mackie Control et activez le port `MCU/HUI` |
| Novation Launchkey MK3 | Cochez son second port (`DAW`) |
| Akai APC Key 25 mk2 | Cochez son second port |
| Korg nanoKONTROL2 | Démarrez-le dans un mode Mackie Control, puis choisissez son type à la main |
| Un autre contrôleur avec un mode Mackie Control | Mettez-le dans ce mode. S'il n'est pas reconnu par son nom, choisissez `Mackie Control Universal` à la main |

Les profils ont été écrits d'après les documents des fabricants. Ils n'ont pas encore été essayés sur un vrai appareil, alors [dites-nous](https://github.com/Ka1-S/LYNX-SHARE/issues) comment le vôtre fonctionne.

L'Akai MPK mini et l'Akai Fire n'ont pas encore de profil. Liez-les comme aux étapes 3 et 4.

## 3. Lier un bouton rotatif ou un fader

1. Cliquez avec le bouton droit sur le bouton rotatif ou le fader dans LYNX SHARE.
2. Choisissez `Lien rapide : bougez un bouton du contrôleur (LYNX)`.
3. Bougez le bouton rotatif ou le fader de votre contrôleur. Il est lié, et le lien est enregistré avec le projet.

Pour les boutons d'un instrument, ouvrez l'instrument et faites de même pour chaque bouton.

## 4. Lier lecture, arrêt, enregistrement et clips

1. Choisissez `Options › Mode d'assignation MIDI`. Dans la [disposition par lancement de clips](/wiki/layouts/), appuyez sur `Ctrl+M`.
2. Tout ce qui peut être mappé est coloré. Cliquez sur lecture, arrêt ou enregistrement. Dans la disposition par lancement de clips, vous pouvez aussi cliquer sur un clip, une scène ou `Enregistrement de session`.
3. Appuyez sur le bouton ou le pad de votre contrôleur.
4. Désactivez `Mode d'assignation MIDI` de la même façon. Les mappages agissent maintenant.

Si les boutons de transport de votre clavier peuvent envoyer du MMC (MIDI Machine Control), choisissez-le sur le clavier, avec le numéro d'appareil 127 (tous) ou 0. Lecture, arrêt et enregistrement marchent alors sans rien lier, et les retour et avance rapides se déplacent d'une mesure. Un appui qui arrive à la fois en MMC et comme note mappée compte une seule fois. Son interrupteur est `Lecture, arrêt et enregistrement avec les boutons MMC (LYNX)` dans les réglages MIDI, activé par défaut.

## 5. Jouer des clips avec les pads

Choisissez `Vue › Disposition › Lancement de clips (Ableton Live)` pour voir la grille de clips. Avec un Akai APC Key 25 mk2 ou un Novation Launchkey MK3, les pads en montrent une partie. Avec tout autre contrôleur, mappez les pads voulus comme à l'étape 4.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Passer les pads des steps aux clips | Shift + Play | Device Lock |
| Jouer un clip, ou enregistrer dans un emplacement vide d'une piste armée | Son pad | Son pad |
| Jouer une scène | Scene Launch, un bouton par rangée | Le bouton `>` joue la rangée du haut |
| Arrêter | Un bouton de piste, ou Stop All Clips | Stop / Solo / Mute arrête tous les clips |
| Aller à d'autres pistes et scènes | Shift + les boutons de piste 1 à 4 | Les boutons de piste et de scène |

Un pad allumé contient un clip. Il devient vert pendant que le clip joue, clignote pendant que le clip attend son tour et il est rouge pendant qu'il enregistre.

## Si rien ne se passe

- Sous Windows, beaucoup de contrôleurs ne peuvent être utilisés que par un seul programme à la fois. Fermez les autres programmes de musique et l'application du fabricant, puis cliquez sur `Actualiser la liste des périphériques`.
- Les lumières restent éteintes : lisez la ligne à côté de `Type de contrôleur`. Elle nomme le port auquel les lumières sont envoyées.
- Un bouton ou un fader d'un profil ne fait rien au début : il prend la main dès qu'il atteint la valeur à l'écran, pour que rien ne saute. Celui que vous avez lié à la main change la valeur aussitôt. Activez `Reprise (mode takeover)` dans les réglages MIDI pour qu'il attende aussi.

Quelque chose ne va pas avec le vôtre ? [Dites-le-nous](https://github.com/Ka1-S/LYNX-SHARE/issues), s'il vous plaît.

## Voir aussi

- [Contrôleurs MIDI](/wiki/midi-controllers/)
- [Dispositions](/wiki/layouts/)
- [Enregistrement](/wiki/recording/)
- [Jouer un synthé matériel](/wiki/hardware-synth/)
