---
source: b10a71b4f9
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
| Akai Fire | Rien. S'il n'est pas reconnu par son nom, choisissez `Akai Fire` à la main |
| Korg nanoKONTROL2 | Démarrez-le dans un mode Mackie Control, puis choisissez son type à la main |
| Un autre contrôleur avec un mode Mackie Control | Mettez-le dans ce mode. S'il n'est pas reconnu par son nom, choisissez `Mackie Control Universal` à la main |

Les profils ont été écrits d'après les documents des fabricants. Ils n'ont pas encore été essayés sur un vrai appareil, alors [dites-nous](https://github.com/Ka1-S/LYNX-SHARE/issues) comment le vôtre fonctionne.

L'Akai MPK mini n'a pas encore de profil. Liez-le comme aux étapes 3 et 4.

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

Choisissez `Vue › Disposition › Lancement de clips (Ableton Live)` pour voir la grille de clips. Avec un Akai APC Key 25 mk2, un Akai Fire ou un Novation Launchkey MK3, les pads en montrent une partie. Avec tout autre contrôleur, mappez les pads voulus comme à l'étape 4.

| | Akai APC Key 25 mk2 | Novation Launchkey MK3 |
|---|---|---|
| Passer les pads des steps aux clips | Shift + Play | Device Lock |
| Jouer un clip, ou enregistrer dans un emplacement vide d'une piste armée | Son pad | Son pad |
| Jouer une scène | Scene Launch, un bouton par rangée | Le bouton `>` joue la rangée du haut |
| Arrêter | Un bouton de piste, ou Stop All Clips | Stop / Solo / Mute arrête tous les clips |
| Aller à d'autres pistes et scènes | Shift + les boutons de piste 1 à 4 | Les boutons de piste et de scène |

Un pad allumé contient un clip. Il devient vert pendant que le clip joue, clignote pendant que le clip attend son tour et il est rouge pendant qu'il enregistre.

## 6. Utiliser un Akai Fire

Les quatre boutons de mode choisissent ce que font les 64 pads.

| Mode | Les pads |
|---|---|
| STEP | Une rangée est un canal, un pad est un pas. Appuyez pour le poser, appuyez encore pour l'enlever |
| NOTE | Jouent le canal sélectionné, comme les touches d'un piano ou avec une quarte par rangée. Pour changer, appuyez sur SELECT puis tournez-le |
| DRUM | Jouent les pads du FPC, les tranches d'un slicer ou, après SELECT, un pad par canal |
| PERFORM | Jouent les clips à l'écran : la grille de clips de la disposition par lancement de clips, ou la Playlist en mode performance |

- Tournez SELECT pour parcourir les rangées. Les boutons GRID parcourent les pas, les octaves ou les clips.
- Maintenez le pad d'un pas et tournez un potentiomètre pour modifier ce pas : sa vélocité, son panoramique, Mod X ou Mod Y. SELECT continue de déplacer les rangées pendant que vous tenez un pad.
- Le bouton à côté des potentiomètres choisit ce qu'ils contrôlent : le canal, la piste du mixeur ou l'instrument. User 1 correspond aux contrôles 1 à 4 de l'instrument, User 2 aux contrôles 5 à 8. Un potentiomètre lié à la main suit votre lien dans les quatre cas.
- Sans clip à l'écran, les pads de PERFORM restent éteints.

Akai ne publie aucune table MIDI pour le Fire, son profil suit donc la [description de SEGGER](https://blog.segger.com/decoding-the-akai-fire-part-1/). Il n'a pas encore été essayé sur un vrai appareil non plus. Le petit écran n'est pas utilisé pour l'instant.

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
