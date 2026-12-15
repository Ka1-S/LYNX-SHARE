---
source: 87922c9b71
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La disposition par lancement de clips : une grille de clips avec des scènes à côté de la Playlist](/assets/img/cliplaunch.webp)

LYNX SHARE démarre dans la disposition Pattern : un Channel Rack, des patterns et une Playlist. La disposition par lancement de clips est facultative et ajoute une grille de clips avec des scènes à côté de la Playlist. LYNX SHARE lit et écrit les sets `.als`. Il n'est pas affilié à Ableton.

Cette page convient aussi aux utilisateurs de Bitwig Studio : la grille de clips fonctionne de la même façon, et les fichiers DAWproject (`.dawproject`) de Bitwig s'ouvrent avec `Fichier › Ouvrir...` et sont écrits par `Fichier › Exporter › DAWproject (.dawproject)...`.

## Vos premiers pas

1. **Choisissez la disposition.** Au premier démarrage de LYNX SHARE, une carte de bienvenue demande d'où vous venez. Cliquez sur `Ableton Live ou Bitwig` : la disposition par lancement de clips s'ouvre. Plus tard, `Vue › Style de disposition › Disposition par lancement de clips` y bascule à tout moment.
2. **Remplissez un slot.** Glissez un sample ou un pattern du Browser dans un slot, ou faites un clic droit sur un slot vide et choisissez `Placer un pattern ici`.
3. **Lancez.** Cliquez sur le triangle à gauche d'un clip, ou sur le triangle d'une scène dans la colonne `Scènes` pour lancer toute la ligne. Ou ouvrez l'un de vos sets `.als` (ci-dessous).

Ce qui est différent de Live :

- La Playlist est l'arrangement, et ses pistes sont les colonnes de la grille. Une piste qui a lancé un clip reste sur la grille jusqu'à ce que vous appuyiez sur `Retour à la Playlist`.
- En dehors de la grille, les touches suivent FL Studio. `Ctrl+Z` annule une étape, et rétablit si vous appuyez de nouveau.
- Seuls certains appareils propres à Live sont convertis (voir À savoir). Les plugins tiers sont repris avec leur état.
- La disposition Pattern, la façon de travailler de FL Studio avec un Channel Rack et des patterns, fonctionne sur le même projet.

## Ouvrir un set Live

1. Choisissez `Fichier › Ouvrir...` (`Ctrl+O`) et sélectionnez le `.als`. Les sets enregistrés par Live 11 et Live 12 sont lus.
2. Choisissez `Vue › Style de disposition › Disposition par lancement de clips` pour travailler avec la grille de clips, où vont les clips Session et les scènes du set.
3. Utilisez le sélecteur `Grid / Both / Song` dans la barre de titre de la Playlist pour afficher la grille, la Playlist, ou les deux.
4. Choisissez `Fichier › Enregistrer`. Il demande où écrire un fichier `.lynx`. Le `.als` n'est pas modifié.

`Vue › Style de disposition › Disposition Pattern (par défaut)` revient en arrière. Le même choix se trouve dans `Options › Réglages généraux...`. Les patterns et le Channel Rack restent disponibles dans les deux dispositions.

## Correspondances

| Dans Live | Dans LYNX SHARE |
|---|---|
| Vue Session | La grille de clips de la disposition par lancement de clips |
| Vue Arrangement | La Playlist |
| Pistes | Pistes de la Playlist, qui sont les colonnes de la grille de clips |
| Scènes | Scènes, les lignes de la grille de clips. Une scène peut régler le tempo quand elle est lancée |
| Quantification de lancement | `Global`, `Aucun`, de 8 mesures à 1 mesure, ou une valeur de note de 1/2 à 1/32, par clip si vous le souhaitez |
| Modes de lancement | `Déclencheur`, `Gate`, `Bascule` et `Répétitions` |
| Actions de suite | Action A et Action B, avec une probabilité pour chacune |
| Boutons d'arrêt de clip | Un slot vide peut avoir un bouton d'arrêt |
| Retour à l'Arrangement | `Retour à la Playlist` |
| Modes de warp | `Temps`, `Tons`, `Texture`, `Re-Pitch`, `Complexe` et `Complex Pro` dans la vue de clip de la disposition par lancement de clips ; voir [Modes d'étirement et de warp](/wiki/stretch-and-warp-modes/) |
| Simpler, Sampler et racks de batterie | Les samplers de LYNX SHARE |
| Set `.als` | Fichier de projet `.lynx` |

## La grille de clips

Un slot contient un clip de pattern ou un clip audio.

- Une piste ne joue qu'un clip à la fois. Un clip lancé remplace celui qui joue.
- Un lancement attend le prochain pas de la quantification de lancement.
- `Legato` démarre le nouveau clip à la position qu'avait atteinte le clip remplacé. `Boucle` se règle clip par clip.
- Les scènes peuvent être insérées, supprimées et renommées.
- Une piste qui a lancé un clip reste muette dans la Playlist jusqu'à ce que vous appuyiez sur `Retour à la Playlist`. Une option rend les pistes quand le transport s'arrête.

Les actions de suite s'exécutent après un certain nombre de mesures ou de passages du clip. Les actions sont `Aucune action`, `Arrêter`, `Rejouer`, `Précédent`, `Suiv.`, `Premier`, `Dernier`, `N'importe lequel` et `Autres`. Un interrupteur active ou désactive les actions de suite pour toute la grille.

Sélectionnez plusieurs clips et choisissez `Créer une chaîne d'actions suivantes` dans leur menu (`Ctrl+Shift+Enter`), comme dans Live : chaque clip joue une fois et passe au suivant, et le dernier retourne au premier. L'audio déposé dans la grille ou la Playlist de la disposition par lancement de clips est calé sur le tempo du projet (`L'audio déposé dans la disposition Clip-launch suit le tempo` dans les extras LYNX).

## Ce qui est importé d'un .als

- Les pistes MIDI, audio, de groupe et de retour, le tempo, la signature, les locators, la boucle, les réglages du mixer (volume, pan, muet, solo, envois) et leur automation.
- Les plugins VST2 et VST3 avec leur état, si le même plugin est installé. Voir [Plugins tiers](/wiki/plugins/).
- Les clips Session et les scènes, dans la grille de clips, avec leur mode de lancement, leur quantification, leur legato, leur boucle, leurs actions de suite et leurs boutons d'arrêt. Pour les placer plutôt sur la Playlist, une section par scène, modifiez `Clips de session des sets Live` dans `Options › Réglages généraux...`.
- Les enveloppes de clips MIDI (l'automation de clip de Live), comme voies d'événements du pattern du clip. Les enveloppes des appareils qui ne sont pas convertis figurent dans le rapport.
- Les notes hors des bornes d'un clip. Un clip qui ne joue qu'une fois les conserve : elles reviennent quand vous déplacez ses bornes et quand le set est exporté de nouveau.
- Les marqueurs de warp.

## Exporter un .als

1. Choisissez `Fichier › Exporter › Set Ableton Live (.als)...`.
2. Sous `Enregistrer pour`, choisissez `Live 12` ou `Live 11 (s'ouvre aussi dans Live 12)`.
3. Sous `Échantillons`, copiez-les dans le dossier de projet du set ou référencez-les là où ils se trouvent.
4. Choisissez un dossier. Le set est enregistré sous `<name> Project/<name>.als`.

| Écrit | Non écrit |
|---|---|
| Une piste MIDI par canal, avec ses notes en clips MIDI | Les instruments et effets propres à LYNX SHARE, sauf Helix, qui devient Wavetable. Leurs pistes et leurs notes sont conservées |
| Des pistes audio avec étirement, transposition, gain, fondus et mode de warp | L'automation des paramètres d'effets |
| Groupes, retours et envois | Les routages d'insert à insert |
| Plugins VST2 et VST3 avec leur état | |
| Marqueurs, et automation du volume, du pan et du tempo | |
| Enveloppes de clips MIDI du volume, du pan et des envois de la piste | |
| La grille de clips en clips Session et scènes, racks et Drum Racks | |

Un rapport après l'export liste ce qui a été laissé de côté.

## Les appareils de Live et ce qu'ils deviennent

Quand vous ouvrez un set `.als`, chaque appareil de Live est cherché dans ce tableau. Les réglages et l'automation de l'appareil passent là où le tableau l'indique ; le rapport d'import liste tout ce qui a été laissé de côté.

| Appareil Live | Devient dans LYNX SHARE |
|---|---|
| Simpler, Sampler | Un canal Sampler, avec ses zones, enveloppes, filtre et boucle |
| Drum Rack, Instrument Rack, Audio Effect Rack | Le Drum Rack, l'Instrument Rack et l'Audio Effect Rack, avec chaînes et macros |
| Operator | Tetra |
| Wavetable | Helix |
| Meld | Braid |
| Drift | Le Synth intégré |
| EQ Eight | Facet EQ |
| EQ Three | Prism Multiband (3 bandes) |
| Channel EQ | EQ |
| Utility | Utility |
| Delay, Echo | Echoform |
| Grain Delay | Echoform en mode Pitch |
| Reverb | Atrium |
| Hybrid Reverb | Un Audio Effect Rack construit avec Atrium (Halo pour Shimmer), Fruity Convolver, Facet EQ et Utility |
| Compressor | Crest Compressor (Sentry Gate en mode Expand) |
| Glue Compressor | Crest Compressor, style Bus |
| Multiband Dynamics | Prism Multiband |
| Limiter | Apex Limiter |
| Gate | Sentry Gate |
| Saturator | Ember Saturator |
| Overdrive | Distortion |
| Amp | Fret Channel (approché) |
| Cabinet | Facet EQ (approché) |
| Pedal, Dynamic Tube | Ember Saturator (approché) |
| Drum Buss | Anvil Bus |
| Roar | Un Audio Effect Rack construit avec Ember Saturator ou Lo-fi, Filter, Facet EQ, Crest Compressor et Utility |
| Auto Filter, Auto Filter Legacy | Filter, avec un Peak Controller pour son LFO ou son suiveur d'enveloppe |
| Chorus-Ensemble, Chorus Legacy | Chorus |
| Auto Pan-Tremolo | Auto-pan (approché) |
| Auto Pan Legacy | Auto-pan, quand il est utilisé comme panoramiqueur |
| Phaser-Flanger | Fruity Phaser, Fruity Flanger ou Orbit (Doubler), selon son mode |
| Spectrum | Wave Candy |
| Redux | Lo-fi |
| Erosion, Erosion Legacy | Corrode |
| Vinyl Distortion | Platter |
| Corpus | Soundboard |
| Spectral Time | Timeprism |
| Spectral Resonator | Harmonia |
| Looper | Un Edison vide, ou un Utility muet |
| Arpeggiator | L'arpégiateur du canal |
| Chord, Pitch, Velocity, Note Length | Écrits dans les notes des clips |
| MIDI Effect Rack | Ses appareils comme sur la piste, ou écrits dans les notes |
| Plugins VST, VST3 et AU | Le même plugin, avec son état enregistré |

Ces appareils de Live n'ont pas encore d'équivalent. Ils sont abandonnés, et le rapport d'import les liste : Analog, Electric, Tension, Collision, Impulse, Drum Sampler, External Instrument, Beat Repeat, Vocoder, Auto Shift, Shifter, Resonators, Redux Legacy, Filter Delay, Tuner, External Audio Effect, les anciens Phaser, Flanger et Frequency Shifter, les effets MIDI Scale, Random et CC Control, et les appareils Max for Live. Un instrument abandonné laisse sa piste avec le Synth intégré, pour que les notes jouent quand même.

## À savoir

- Beaucoup d'appareils propres à Live arrivent sous forme d'appareils LYNX SHARE, avec leurs réglages et leur automation : EQ Eight, EQ Three, Channel EQ, Compressor, Glue Compressor, Multiband Dynamics, Limiter, Gate, Utility, Reverb, Hybrid Reverb, Delay, Echo, Grain Delay, Auto Filter, Saturator, Overdrive, Roar, Erosion, Vinyl Distortion, Corpus, Chorus-Ensemble, Redux, Auto Pan, Drum Buss, Spectral Time, Spectral Resonator, Looper, Simpler, Sampler, Drift, Operator, Wavetable et Meld, et, de façon approchée, Amp, Cabinet, Pedal, Dynamic Tube, Auto Pan-Tremolo et Phaser-Flanger. Les autres sont abandonnés et listés dans le rapport d'import.
- Les Instrument Racks et les Audio Effect Racks arrivent avec leurs chaînes, leurs zones et leurs macros, et un Drum Rack devient le Drum Rack de LYNX SHARE. L'Arpeggiator de Live devient l'arpégiateur du canal. Pitch, Velocity, Chord, Note Length et les MIDI Effect Racks sont écrits dans les notes.
- Le rapport d'import liste ce qui a été laissé de côté.
- Dans la vue des appareils, un rack affiche en ligne les appareils de ses chaînes, et le mode Macro Map (les boutons `Map` du rack) donne un paramètre d'appareil à une macro, comme dans Live.
- Le mixer Session a l'interrupteur Solo / Cue de Live, avec une `Cue Out` pour votre casque et un `Volume de pré-écoute`.
- Live rogne les clips audio qui se chevauchent dans un set exporté.
- Les marqueurs de warp d'un set Live sont conservés à l'import et réécrits à l'export.

## Voir aussi

- [Playlist](/wiki/playlist/)
- [Dispositions](/wiki/layouts/)
- [Importer des projets](/wiki/importing-projects/)
- [Formats de fichiers](/wiki/file-formats/)
- [Deux dispositions dans un seul programme](/why/#workflows)
- [Apprendre : tutoriels](/learn/)
