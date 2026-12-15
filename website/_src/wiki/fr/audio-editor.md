---
source: 70af28b5b5
review: machine-translated, native review due in 0.1.36 (round 190yq)
---
L'éditeur audio affiche un élément audio sous forme de forme d'onde ou de spectrogramme. Ses fonctions suivent Edison de FL Studio. Vous sélectionnez une partie, la modifiez, puis envoyez le résultat vers la [Playlist](/wiki/playlist/) ou vers un canal Sampler. Vos modifications restent dans l'éditeur jusqu'à ce que vous les envoyiez ou les enregistriez.

## L'ouvrir

| Où | Ce qui s'ouvre |
|---|---|
| `Vue › Éditeur audio` | Le sample du canal Sampler sélectionné, ou un éditeur vide si aucun canal sample n'est sélectionné. Il n'a pas de touche par défaut ; définissez-en une dans le gestionnaire de [Raccourcis](/wiki/shortcuts/) (`Ouvrir l'éditeur audio`) |
| `Éditer › Éditeur audio...` | Un éditeur vide, pour enregistrer dedans ou ouvrir un fichier |
| Channel rack, clic droit sur le nom d'un canal Sampler › `Modifier le sample dans l'éditeur audio...` | Le sample de ce canal |
| Page Sampler, clic droit sur la forme d'onde › `Modifier dans l'éditeur audio` | Le sample de ce canal. Voir [Réglages du canal](/wiki/channel-settings/) |
| Playlist, menu d'un clip audio › `Éditer l'échantillon` | Le sample du clip |
| Browser, menu d'un sample › `Modifier dans l'éditeur audio...` | Ce fichier |
| Mixer, menu d'un insert › `Éditeur audio (enregistrer cet insert)...` | Un éditeur prêt à enregistrer cet insert |
| Menu du bouton d'enregistrement › `Enregistrer dans l'éditeur audio...` | Un éditeur vide |

Dans la disposition Clip-launch, le bouton `Éditer` de la Clip View d'un clip audio ouvre le sample dans la fenêtre de l'éditeur.

## Sélectionner

1. Faites glisser sur la forme d'onde pour sélectionner une partie.
2. `Shift`+clic déplace le bord le plus proche de la sélection à l'endroit du clic.
3. `Ctrl`+clic place le curseur sans faire de sélection.
4. Un double-clic sélectionne la région sous la souris. S'il n'y en a pas, il sélectionne la portion comprise entre les marqueurs autour, ou tout.
5. `Ctrl+A` sélectionne tout. `Esc` supprime la sélection.

Les outils agissent sur la sélection, ou sur tout l'audio quand rien n'est sélectionné. `Couper`, `Delete`, `Rogner` et `Silence` demandent une sélection.

La molette zoome autour de la souris et `Shift`+molette fait défiler. `Vue › La molette fait défiler (LYNX)` inverse cela : la molette fait défiler et `Ctrl`+molette zoome.

## Le menu Edit

Le bouton de menu de l'éditeur propose `Fichier`, `Format`, `Éditer`, `Sélectionner`, `Outils`, `Régions`, `Vue`, `Magnétisme` et `Enregistrer`. Faites un clic droit sur la forme d'onde pour la plupart des éléments Edit.

| Élément | Fonction |
|---|---|
| `Couper`, `Copier` | Coupe ou copie la sélection |
| `Coller en insérant` | Insère le presse-papiers au niveau du curseur |
| `Coller en remplaçant` | Remplace la sélection par le presse-papiers |
| `Coller en mixant` | Mélange le presse-papiers à l'audio |
| `Coller en étirant` | Ajuste le presse-papiers à la durée de la sélection |
| `Delete` | Supprime la sélection |
| `Effacer (silence)` | Rend la sélection silencieuse |
| `Rogner (garder la sélection)` | Ne garde que la sélection (`Ctrl+Del`, comme dans Edison) |
| `Insérer du silence...` | Ajoute du silence au niveau du curseur (`Ins`, comme dans Edison) |
| `Édition sans clics (douce)` | Coupe, supprime, rogne, colle et rend silencieux sans clics sur les bords |

Le menu propose aussi `Coller en mixant (enveloppe)`, `Coller en mixant (spectral)...`, `Coller en remplaçant (batterie)`, `Envoyer la sélection vers un nouveau canal Sampler` et `Supprimer la partie après la boucle`.

## Outils et barre d'outils

Le menu `Outils` est regroupé en `Enveloppe`, `Amplitude`, `Forme d'onde`, `Temps`, `Canaux`, `Synthèse`, `Scripts`, `Noise gate`, `Spectral`, `Régions` et `Analyse`. Il contient entre autres `Amplitude...`, `Normaliser`, `Fondu entrant`, `Fondu sortant`, `Courbe du fondu`, `Inverser`, `Étirement / changement de hauteur...`, `Rééchantillonner...`, `Nettoyer (débruitage)...`, `Égaliser...`, `Réverbération à convolution...` et `Convertir en MIDI`.

La barre d'outils a des boutons pour les modifications courantes : `Couper`, `Copier`, `Coller`, `Delete`, `Rogner`, `Silence`, `Fondu entrant`, `Fondu sortant`, la courbe de fondu, `Normaliser`, `Amplitude...`, `Inverser`, `Inverser`, `Centre`, `Étirer...`, `Rééchantillonner...`, `Marqueur`, `Région` et `Définir la boucle`.

Un outil avec des réglages ouvre sa propre fenêtre avec `Réinitialiser`, `Pré-écoute`, `Accepter` et `Annuler`. `Accepter` crée une seule étape d'annulation.

## Annuler

L'éditeur a sa propre liste d'annulation, distincte de celle du projet. `Ctrl+Z` annule et `Ctrl+Y` rétablit les étapes de l'éditeur. Le bouton `Historique des annulations` les liste.

Quand vous fermez un éditeur contenant des modifications non envoyées, il demande d'abord : `Envoyer vers le canal` (ou `Enregistrer sous...`), `Ne pas enregistrer` ou `Annuler`.

## Envoyer le résultat

Le bouton `Envoyer` propose :

| Élément | Fonction |
|---|---|
| `Envoyer vers la Playlist comme clip audio` | Place l'audio dans la Playlist |
| `Envoyer vers le canal sélectionné` | Donne l'audio au canal Sampler sélectionné |
| `Envoyer vers un nouveau canal Sampler` | Crée un nouveau canal avec l'audio |
| `Envoyer la sélection vers un nouveau canal Sampler` | Pareil, avec la sélection seulement |
| `Replace the sample of "..."` | Rend l'audio au canal d'où il vient |

`Fichier › Enregistrer en WAV` l'enregistre en fichier 16 bits, 24 bits ou 32 bits flottant. Le bouton de glisser-déposer fait glisser la sélection, ou tout l'audio, vers la Playlist ou le Channel rack.

## Déposer un fichier

Déposez un fichier audio depuis le [Browser](/wiki/browser/) ou votre système sur l'éditeur. Tant que vous le maintenez au-dessus de la forme d'onde, celle-ci est entourée et indique ce que fait le dépôt.

- Un éditeur vide ouvre le fichier.
- Au-dessus d'un audio, le fichier le remplace. C'est une seule étape d'annulation : `Ctrl+Z` ramène l'ancien audio.
- Maintenez `Ctrl` pendant le dépôt pour insérer plutôt le fichier au niveau du curseur.

## Touches

Elles fonctionnent tant que l'éditeur a le focus.

| Touche | Fonction |
|---|---|
| `Space` | Lecture ou arrêt |
| `R` | Enregistrer |
| `Del` | Supprimer la sélection |
| `Ctrl+Del` | Rogner : ne garder que la sélection |
| `Ins` | Insérer du silence au niveau du curseur |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Couper, copier, coller |
| `Ctrl+Z` / `Ctrl+Y` | Annuler, rétablir |
| `Ctrl+S` | Enregistrer en WAV |
| `Home` / `End` | Curseur au début ou à la fin |
| `M` | Ajouter un marqueur au niveau du curseur |
| `L` | Lire en boucle |
| `S` | Forme d'onde ou spectrogramme |
| `E` | Ce que la souris modifie : la forme d'onde ou une enveloppe |
| `C` | Édition sans clics activée ou désactivée |
| `F` | Dézoomer complètement |
| `+` / `-` | Zoomer ou dézoomer |
| `1` to `5` | Mode de magnétisme |
| `F2` | Propriétés du sample |

## Voir aussi

- [Enregistrement](/wiki/recording/)
- [Réglages du canal](/wiki/channel-settings/)
- [Playlist](/wiki/playlist/)
- [Historique d'annulation](/wiki/undo-history/)
