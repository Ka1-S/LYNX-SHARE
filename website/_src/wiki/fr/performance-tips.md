---
source: 034d49993c
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
L'indicateur `CPU` de la barre d'outils montre quelle part d'un cœur de processeur l'audio utilise. 100 % signifie qu'un cœur est occupé pendant toute la durée de l'audio. Quand il approche du maximum, le son crépite. Les étapes ci-dessous vont de la plus rapide à la plus importante.

## 1. Trouver ce qui est lourd

1. Ouvrez `Outils › Moniteur de performances des plugins...` (un double-clic sur l'indicateur `CPU` l'ouvre aussi).
2. Lancez la lecture du morceau. Chaque plugin ou effet intégré est une ligne, avec `Actuel`, `Moy.`, `Crête`, `Plus long` et `Pics`.
3. Cliquez sur une colonne pour trier. `Plugins uniquement` masque les instruments et effets propres à LYNX SHARE. `Figer` arrête les chiffres pour que vous puissiez les lire, et `Réinitialiser à la lecture` repart de zéro pour les moyennes à chaque lecture.
4. Regardez `Plus long` et `Pics`. Un plugin dont un seul appel prend près de la moitié du temps du buffer est celui qui fait saccader le son, même si sa moyenne est basse.

Quand le son décroche, l'indication nomme aussi le canal ou l'effet le plus lent de ce bloc. Voir [Dépannage](/wiki/troubleshooting/).

## 2. Smart disable

Un effet ou un instrument avec Smart disable n'est pas appelé tant qu'il n'a rien à jouer, donc il ne coûte presque rien en silence. C'est activé par défaut.

- Dans `Options › Réglages audio...`, la section `CPU` contient `Désactivation intelligente`. Si vous le désactivez, chaque effet est traité en permanence, quel que soit son propre interrupteur.
- `Désactivation intelligente pour les nouveaux plugins d'instrument` donne l'interrupteur à chaque nouveau canal d'instrument. Un plugin n'est alors plus appelé tant qu'il ne reçoit pas de notes et que son son est silencieux depuis 4 secondes.
- Le menu de l'emplacement d'effet et le menu de la fenêtre du plugin ont `Désactivation intelligente` pour un seul plugin.
- `Outils › Macros › Basculer la désactivation intelligente de tous les plugins` l'active pour tous d'un coup. LYNX SHARE affiche une astuce avec cet élément quand il est désactivé sur beaucoup d'effets.

Un plugin avec une longue queue, comme une réverbération, continue de jouer jusqu'à ce que sa queue soit silencieuse. Un plugin qui fait du son tout seul (un instrument sans notes, un générateur de bruit) ne doit pas l'avoir activé.

## 3. Effets lourds

La plupart des effets propres à LYNX SHARE coûtent peu. Quelques-uns sont bien plus lourds que les autres, surtout ceux qui modélisent beaucoup ou travaillent sur tout le spectre : par exemple `Fruity Convolver`, `Ember Saturator`, `Quell Denoiser`, `Prism Multiband`, `LuxeVerb`, `Timeprism` et les longues réverbérations. Plusieurs instruments, comme `Kepler`, `Morphine` et `Ogun`, sont lourds aussi.

- Utilisez-en un sur un bus plutôt que sur chaque canal.
- Baissez la qualité ou le suréchantillonnage d'un effet lourd pendant que vous composez, et remontez-les pour l'export.
- `Qualité de rééchantillonnage` dans `Options › Réglages audio...` coûte plus cher à partir de 64 points. Un export utilise toujours le sinc à 32 points.
- Gelez un canal lourd : faites un clic droit dessus dans le Channel rack et choisissez `Figer`. Voir [Channel rack](/wiki/channel-rack/).

## 4. Taille du buffer

Dans `Options › Réglages audio...`, un `Taille du tampon` plus grand donne plus de marge au CPU et moins de craquements, et un plus petit répond plus vite quand vous jouez au clavier. Augmentez-le pendant que vous mixez et baissez-le pendant que vous enregistrez. Voir [Configuration audio](/wiki/audio-setup/).

## 5. Render ahead

`Rendu anticipé (moins de CPU avec de petits tampons)` se trouve dans la section `CPU` de `Options › Réglages audio...`. C'est activé par défaut. Les pistes que personne ne joue en direct sont rendues un peu à l'avance sur un autre thread, si bien qu'un projet lourd tient avec un petit buffer. Les entrées, les canaux que vous jouez et tout ce qu'ils alimentent restent en temps réel. Une modification sur l'une des autres pistes peut s'entendre avec jusqu'à 25 ms de retard environ. Si cela vous gêne, désactivez-le.

`Traitement multithread des générateurs` et `Traitement multithread du mixeur` sont dans la même section. Ils peuvent augmenter les performances du CPU sur un ordinateur à plusieurs cœurs.

## Quelle est l'ampleur de la différence ?

Sur l'ordinateur de l'auteur, les projets de démo de FL Studio, Thief et Exoplanet, tournent dans LYNX SHARE avec environ 0,4 fois le CPU qu'ils utilisent dans FL Studio. Un set Live avec des réverbérations lourdes tourne avec environ 0,6 fois son CPU dans Live. Ce sont des mesures sur un seul ordinateur, pas une promesse, et vos plugins décident du reste.

## Voir aussi

- [Configurer votre audio](/learn/audio-setup/)
- [Dépannage](/wiki/troubleshooting/)
- [Channel rack](/wiki/channel-rack/)
