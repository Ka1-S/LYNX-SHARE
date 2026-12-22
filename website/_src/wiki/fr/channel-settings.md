---
source: 9984128a33
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
Chaque canal du [Channel rack](/wiki/channel-rack/) a sa fenêtre de réglages. Une bande en haut contient les commandes propres au canal. Les onglets à gauche de la bande choisissent une page : la page de l'instrument, `Réglages enveloppe / instrument` pour le Sampler et le synthé, et `Fonctions diverses`, la page clé à molette. Chaque canal a une seule fenêtre. Son titre est le nom du canal, suivi de son insert du Mixer entre crochets.

## L'ouvrir

- Cliquez sur le bouton du nom du canal dans le Channel rack. Cliquez à nouveau pour fermer la fenêtre.
- Faites un clic droit sur le nom du canal. Un canal Sampler propose `Réglages du sampler (hauteur, enveloppe, inversion)...`, le synthé propose `Réglages du synthé (oscillateurs, enveloppe, filtre)...`, et les autres canaux dotés d'une fenêtre proposent `Réglages du canal...`.
- `Fonctions diverses (polyphonie, groupes de coupure, arpégiateur)...` dans le même menu ouvre la fenêtre sur sa page `Fonctions diverses`. Cela fonctionne pour tous les canaux.
- Déposez un sample sur le rack : la fenêtre du nouveau canal s'ouvre. Maintenez `Alt` pendant le dépôt pour la laisser fermée.

Un canal avec un plugin hébergé ouvre à la place la fenêtre propre au plugin. Pour un tel canal, `Fonctions diverses...` ouvre une fenêtre avec la seule page `Fonctions diverses`.

`Vue › Aligner tous les éditeurs de canal` (`Shift+F12`) déplace chaque fenêtre de canal ouverte à l'emplacement de celle qui a le focus. Dans les dispositions Clip-launch et Simple, cet élément se trouve sous `Vue › Fenêtres et outils`.

## La bande d'en-tête

| Élément | Fonction |
|---|---|
| `ON` | Canal activé ou désactivé (muet) |
| `PAN` | Le panoramique du canal |
| `VOL` | Le volume du canal |
| `HAUTEUR` | Accorde le canal dans la plage définie par RANGE. La valeur s'affiche en cents |
| `PLAGE` | Nombre de demi-tons que le bouton PITCH atteint dans chaque sens, de 0 à 48. La valeur par défaut est 2 |
| `TRACK` | L'insert du Mixer par lequel le canal joue. Faites-le glisser ou utilisez la molette pour en choisir un autre. Un double-clic affiche cet insert dans le [Mixer](/wiki/mixer/). Son menu du clic droit propose `Assigner à une piste du Mixer libre` |

Faites un clic droit sur un bouton pour ouvrir son menu de valeur. PAN, VOL et PITCH peuvent être automatisés. Maintenez la souris sur un onglet pour voir son nom.

## La barre de titre de la fenêtre

Lorsque la fenêtre est ancrée dans la fenêtre principale, sa barre de titre a d'autres boutons :

| Élément | Fonction |
|---|---|
| ▸ (`Menu du plugin`) | Le menu du canal : `Piano roll`, `Remplacer`, `Supprimer...`, les presets, `Renommer, couleur et icône...`, `Changer la couleur...`, `Couleur aléatoire`, `Mise à l'échelle` et `Détaché`. Les éléments que la fenêtre ne peut pas exécuter sont grisés. Sa colonne `Canal` contient `Enregistrer l'état du canal sous...`, `Parcourir les états de canal` et `Router vers une piste du Mixer libre` (`Ctrl+L`) |
| Engrenage (`Afficher / masquer l'en-tête`) | Masque ou affiche la bande d'en-tête. La fenêtre de chaque canal garde ce choix |
| `-` (`Réduire à la barre de titre`) | Réduit la fenêtre à sa barre de titre. Cliquez à nouveau pour retrouver toute la fenêtre. La fenêtre s'ouvrira de la même façon la fois suivante |
| Nom du preset et flèches | Affichés pour les instruments avec presets. Cliquez sur le nom pour la liste, ou parcourez avec les flèches |

Faites un clic droit sur la barre de titre pour renommer le canal. `Mise à l'échelle` règle la taille de la fenêtre : `Hôte` ou un pourcentage. La taille est enregistrée avec le projet.

`Détaché` indique si la fenêtre flotte seule au lieu d'être ancrée. Il est défini par `Détacher tous les nouveaux plugins` dans les [Settings](/wiki/settings/).

## Les pages

| Onglet | Affiché pour | Contenu |
|---|---|---|
| `Réglages du sample` | Canaux Sampler et canaux de clip audio | Le sample et sa façon de jouer (voir ci-dessous) |
| `Éditeur du plugin` | Autres instruments intégrés | Les réglages propres à l'instrument |
| `Réglages enveloppe / instrument` | Le Sampler et le synthé | Les enveloppes de filtre et de hauteur, et les LFO |
| `Options du plugin` | Fruity Slicer et quelques autres moteurs FL, à la place de `Réglages enveloppe / instrument` | Les enveloppes et LFO de la voix (Panning, Volume, Mod X, Mod Y, Pitch) et son filtre |
| `Matrice de modulation` | Braid | Quelle enveloppe, quel LFO ou quelle source MIDI agit sur quel bouton de Braid, et de combien |
| `Fonctions diverses` | Tous les canaux | Niveaux, polyphonie, temps, tracking, groupes de coupure, arpégiateur, écho delay |

La fenêtre du Sampler garde une seule taille pour tous ses onglets. Les autres fenêtres prennent la taille de l'onglet affiché.

## La page Sample

| Élément | Fonction |
|---|---|
| Ligne `Fichier` | Le bouton Load (`Charger un fichier sample... / Historique des samples`), `Localiser le sample dans le Browser` et `Retirer le sample` |
| `Contenu` | Les options de chargement de FL, conservées pour les projets FL, et le `Mode de déclic` |
| `Lecture` | `Décalage de départ`, le `Début` et le `End` de la boucle, `Utiliser les points de boucle` et `Boucle ping-pong` |
| `Étirement temporel` | `Hauteur`, `Mult`, `Temps` et la liste `Mode`. Voir [Modes d'étirement et de warp](/wiki/stretch-and-warp-modes/) |
| `Effets précalculés` | `Retirer le décalage DC`, `Normaliser`, `Inverser`, `Inverser la polarité`, `Fondu stéréo`, `Inverser la stéréo`, et les boutons `Début smp`, `Durée`, `Entrée`, `Sortie`, `Fondu enchaîné` et `Rogner` |
| Forme d'onde | Cliquez dessus pour écouter le sample. La molette zoome. Faites glisser le marqueur de départ et les lignes de boucle. Clic droit pour son menu, avec `Recharger`, `Enregistrer sous...`, `Localiser le fichier` et `Modifier dans l'éditeur audio` |

Déposer un sample depuis le [Browser](/wiki/browser/) sur la forme d'onde remplace le sample du canal.

### Extras LYNX

Sous la forme d'onde, le groupe `Extras LYNX` contient les commandes du Sampler que la page de FL Studio ne prévoit pas : `Gain`, `Attack`, `Decay`, `Sustain`, `Release`, `Coupure`, `Résonance`, le type de filtre (`Passe-bas`, `Passe-bande`, `Passe-haut`, `Notch`), `Se coupe lui-même` (une nouvelle note coupe la précédente, pratique pour les hi-hats et les 808), `Porta` et `Modulation (enveloppes et LFO)...`.

Le canal d'un clip audio n'a ni groupe `Lecture` ni extras LYNX, car un clip de la Playlist joue tout son sample.

## La page Misc

| Section | Contenu |
|---|---|
| `Ajustement des niveaux` | Décalages ajoutés aux valeurs de l'en-tête : `Pan`, `Vol`, `Mod X`, `Mod Y` |
| `Polyphonie` | `Max` (le nombre maximal de notes simultanées), `Slide` (la durée du glissando), `Porta` et `Mono` |
| `Temps` | `Gate` (les notes longues sont coupées à cette durée), `Shift` (retarde les notes, jusqu'à un step), `Swing` et `Porta complet` |
| `Suivi` | `Vol` ou `Tonalité`, puis `Pan`, `Mod X`, `Mod Y` et `Médiums` : comment la vélocité ou la touche de la note agit sur ces réglages |
| `Groupe` | Deux cases numériques, `Coupe` (le groupe que ce canal coupe) et `Par` (le groupe qui coupe ce canal), et `Auto-coupure`. Une note de ce canal arrête les canaux dont la case `Par` contient le groupe de sa case `Coupe`. `Auto-coupure` est le même commutateur que `Se coupe lui-même` de la page Sample |
| `Arpégiateur` | Six boutons de direction dans le titre de la section (`Désactivé`, `Up`, `Down`, `Montant et descendant`, `Montant et descendant (collant)`, `Aléatoire`), les boutons `Temps` (durée du step) et `Gate`, les cases numériques `Plage` et `Répétitions`, `Slide` et la liste `Accord` |
| `Écho delay / mode fat` | `Réinj.`, `Pan`, `Mod X`, `Mod Y`, `Hauteur`, `Temps`, `Échos`, `Ping-pong` et `Mode fat` |
| `Fondamentale` | `Réinitialiser` (sur C5), `Activer la hauteur générale`, `Ajouter à la tonalité`, le curseur `Accord fin` (depuis le centre) et un clavier pour choisir la note fondamentale |

## Voir aussi

- [Channel rack](/wiki/channel-rack/)
- [Modes d'étirement et de warp](/wiki/stretch-and-warp-modes/)
- [Éditeur audio](/wiki/audio-editor/)
- [Mixer](/wiki/mixer/)
