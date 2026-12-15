---
source: 548099bc59
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Pour jouer un sample à un autre tempo sans changer sa hauteur, LYNX SHARE l'étire. Il y a plusieurs façons de le faire et chacune convient à un son différent. Le résultat est calculé en arrière-plan et gardé dans un cache, si bien que la première lecture après un changement peut demander un instant.

## Où choisir le mode

| Où | Quels modes sont listés |
|---|---|
| La fenêtre de réglages du canal, section `Étirement temporel`, la liste `Mode` | `Rééchantillonner`, `Général`, `Batterie / transitoires`, `Voix / mono`, `Temps`, `Tons`, `Texture`, `Complexe` |
| La vue de clip d'un clip audio dans la [disposition Clip-launch](/wiki/layouts/), la liste du mode de warp | `Temps`, `Tons`, `Texture`, `Re-Pitch`, `Complexe`, `Complex Pro`, puis sous une ligne `Général`, `Batterie / transitoires`, `Voix / mono` |
| `Outils › Macros › Passer tous les canaux de clip audio en` et `Passer les canaux de clip audio sélectionnés en` | `Rééchantillonner`, `Général`, `Batterie / transitoires`, `Voix / mono`, `Temps`, `Tons`, `Texture`, `Complexe` pour tous les clips audio ou pour les clips audio sélectionnés |

Dans la disposition Clip-launch, le bouton `Warp` active ou désactive le suivi du tempo. Quand il est désactivé, le sample joue à sa propre vitesse. Un changement de mode à cet endroit n'affecte que ce clip : si d'autres clips jouent le même audio, il reçoit sa propre copie.

## Les modes

| Mode | Idéal pour | Remarques |
|---|---|---|
| `Rééchantillonner` (`Re-Pitch` dans la vue de clip) | Les sons pour lesquels un changement de hauteur ne pose pas de problème, comme un ralentissement façon bande, des risers ou des effets sonores | La vitesse et la hauteur changent ensemble. Pas d'artefacts d'étirement, et le plus léger pour le CPU |
| `Général` | Les mix complets, accords, pads, tout ce qui contient beaucoup de sons à la fois | Le mode polyvalent de FL. Les morceaux FL importés avec un sample à hauteur conservée y jouent généralement |
| `Batterie / transitoires` | Les boucles de batterie et les sons percussifs, les pizzicati | Garde les attaques nettes. Utilisez-le à la place de `Général` quand vous accélérez beaucoup une boucle de batterie |
| `Voix / mono` | Une seule voix ou un seul instrument, comme une ligne chantée ou une basse | Fluide pour les sons seuls. Pas pour les mix complets |
| `Temps` | Les boucles rythmiques avec des coups bien marqués | Découpe l'audio en morceaux et déplace les morceaux. Réglages : `Préserver` (où couper : sur les transitoires ou sur une grille de 1 mesure à 1/32), `Loop Off / Loop Forward / Loop Back-and-Forth` pour ce qui remplit le trou quand on ralentit, et `Enveloppe des transitoires` (un fondu sur chaque morceau) |
| `Tons` | Les lignes mélodiques seules, la basse, les instruments solo | Réglé pour les sons à hauteur définie. Réglage : `Taille de grain` |
| `Texture` | Les pads, les ambiances, les sons bruités ou complexes, les effets créatifs | Un étirement granulaire. Réglages : `Taille de grain` et `Flux` (de combien le timing des grains varie au hasard) |
| `Complexe` | Les morceaux entiers et le matériel mixé | Le mode général pour les mix entiers. Il peut adoucir les coups de batterie en cas de fort étirement |
| `Complex Pro` | Les morceaux entiers quand vous les transposez aussi | Ajoute `Formants` (la part du caractère de la voix conservée à la transposition) et `Enveloppe`. Dans la vue de clip seulement |

## Conseils

- Commencez par le mode qui correspond au son. Si le résultat bave, essayez le suivant du tableau.
- Un petit changement de tempo (environ 10 pour cent dans un sens ou dans l'autre) fonctionne dans presque tous les modes. Les gros étirements font ressortir les différences.
- Pour une boucle de batterie accélérée au double de la vitesse, `Batterie / transitoires` ou `Temps` tient mieux que `Général`.
- `Re-Pitch` n'a pas de transposition à lui, car sa hauteur suit sa vitesse.
- `Texture` et `Complex Pro` ont un réglage `Classique` et un réglage `Mesuré` pour l'ancien et le nouveau comportement. Un projet enregistré avant la 0.1.30 garde `Classique`. Le nouveau travail utilise `Mesuré`.

## Quand le tempo est divisé ou doublé

Un détecteur de tempo peut entendre une boucle à la moitié ou au double de sa vitesse réelle : un beat à 140 BPM lu comme 70 BPM, ou un groove à 85 BPM lu comme 170 BPM. Le clip suit alors le projet à la mauvaise vitesse, et ses temps tombent une ligne de grille sur deux ou entre elles.

- Dans `Analyser le sample` (`Outils › Analyser le sample...`), `÷2` et `×2` à côté du tempo divisent ou doublent la lecture avant que vous l'utilisiez.
- `Détecter le tempo` demande la plage de tempo où le sample a le plus de chances de se trouver. Choisissez la plage qui contient le vrai tempo, ou tapez le tempo.
- `Auto-warp` prend d'abord un tempo écrit dans le nom du fichier, comme `loop 140 bpm`. Sans lui, une boucle d'une minute au plus est lue comme 1, 2, 4, 8 temps ou plus, le nombre qui s'approche le plus du tempo du projet. Réglez donc le tempo du projet près de celui de la boucle, ou mettez le tempo dans le nom du fichier, avant de le lancer. Si les marqueurs tombent encore un temps sur deux, annulez avec `Ctrl+Z`, corrigez le tempo et relancez-le.

## Modes FL Studio et projets

FL Studio liste plus de modes d'étirement que LYNX SHARE. Dans un projet venu de FL Studio, un clip audio garde le nom de son mode et retourne dans le `.flp` sans changement, mais il joue avec le plus proche des modes de LYNX SHARE : les généraux comme `Général`, ceux de batterie ou de transitoires comme `Batterie / transitoires`, ceux de mono ou de parole comme `Voix / mono`. Les modes de tranches jouent comme `Batterie / transitoires`. Le son ne sera pas identique à celui de FL Studio, car le moteur est différent.

Les sets Live gardent le mode de warp et les marqueurs de warp de chaque clip à l'import et à l'export `.als`, voir [Venir d'Ableton Live](/wiki/coming-from-ableton/) et [Importer des projets](/wiki/importing-projects/).

## Voir aussi

- [Playlist](/wiki/playlist/)
- [Channel Rack](/wiki/channel-rack/)
- [Venir d'Ableton Live](/wiki/coming-from-ableton/)
