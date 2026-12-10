---
source: 5fd4d910c0
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Deux outils font sortir le son de LYNX SHARE vers du vrai matériel. `Destination de la sortie audio` envoie un insert vers les sorties de votre interface audio. `Hardware Insert` est un effet qui envoie le son dehors, le reprend et l'aligne avec le reste du mix.

Les deux demandent un périphérique audio avec plus d'une sortie ou d'une entrée. Choisissez-le d'abord dans [Configuration audio](/wiki/audio-setup/).

## Envoyer un insert vers une sortie

1. Ouvrez le [Mixer](/wiki/mixer/) et sélectionnez un insert.
2. Dans le panneau d'effets, cliquez sur la zone de sortie en bas. Son menu a pour titre `Destination de la sortie audio`.
3. Ouvrez `Envoyer vers une sortie matérielle (facultatif)`. Sur le Master, il s'appelle `Sortie matérielle`.
4. Choisissez une `Paire stéréo`, ou une sortie unique sous `Mono (une sortie)`.

L'insert continue de jouer par le Master. La sortie matérielle est une copie supplémentaire de son signal après le fader. Elle est retardée pour rester en place avec le Master.

Pour une sortie unique, chaque canal a un petit menu :

| Choix | Ce qui sort |
|---|---|
| `Somme G + D (mono)` | Gauche et droite mélangées. Un son centré garde son niveau |
| `Côté gauche seul` | Le côté gauche |
| `Côté droit seul` | Le côté droit |

`Revenir au Master uniquement` retire la sortie supplémentaire. Sur le Master, `Revenir à la sortie par défaut` revient à la première paire, et `(aucun)` coupe la sortie propre du Master. Un choix que le périphérique n'a pas est affiché comme `(manquant)`. La note sous la liste vous le rappelle quand votre périphérique n'a que 2 sorties.

Utilisez cela pour les mix casque, les contrôleurs de monitoring et les rigs live. `Fichier › Exporter` peut aussi toutes les écrire dans un seul fichier : dans la fenêtre d'export, réglez `Canaux` sur `Sorties matérielles, un canal chacune (LYNX)`.

## Passer une piste dans du matériel externe

`Hardware Insert` est un extra de LYNX SHARE. Ajoutez-le à un emplacement d'effet comme n'importe quel effet.

| Contrôle | Ce qu'il fait |
|---|---|
| `Envoyer`, `Return` | Niveau à l'aller et niveau au retour, 24 dB dans les deux sens |
| `Dry/wet` | `Dry/wet` à sa valeur par défaut n'envoie que le retour. Baissez-le pour mélanger l'original |
| `Inverser` | Inverse la phase du retour |
| `Sortie`, `Output mono` | La sortie du périphérique où votre matériel est branché, en paire ou en mono |
| `Entrée`, `Input stereo` | L'entrée du périphérique sur laquelle revient le retour, en paire ou en canal unique |
| `Ping` | Mesure l'aller-retour |

Faites ceci une fois par configuration :

1. Câblez la sortie vers votre matériel et le matériel vers une entrée.
2. Choisissez `Sortie` et `Entrée`. Tant que vous ne l'avez pas fait, l'éditeur affiche `Choisissez la sortie et l'entrée auxquelles votre matériel est relié`.
3. Cliquez sur `Ping`. LYNX SHARE envoie quelques clics et les écoute sur le retour. La fenêtre montre l'aller-retour en échantillons et en millisecondes, puis `Mesuré : délai compensé`.

L'aller-retour est annoncé comme le délai du plugin, donc les autres pistes sont retardées de la même quantité et tout reste en place. Si un ping échoue, la fenêtre dit pourquoi : aucun clic n'est revenu (vérifiez le câble et le niveau de retour), des clics manquaient, ou l'aller-retour n'était pas stable.

Si vous changez le périphérique audio ou la taille du tampon, le temps mesuré ne convient plus. LYNX SHARE demande `Ping maintenant` ou `Plus tard` quand il le remarque, et l'insert affiche `Mesuré pour une autre configuration audio`.

## Exports

Le matériel ne peut pas aller plus vite que le morceau, donc un export normal fait passer le signal sec par un Hardware Insert, toujours retardé pour rester aligné. Pour garder le retour dans le fichier, cochez `Rendre via le matériel en temps réel` dans la fenêtre d'export. L'export dure alors aussi longtemps que le morceau et il faut laisser le transport tranquille. Voir [Exporter](/wiki/exporting/).

## Voir aussi

- [Mixer](/wiki/mixer/)
- [Configuration audio](/wiki/audio-setup/)
- [Enregistrement](/wiki/recording/)
