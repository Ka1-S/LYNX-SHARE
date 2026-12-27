---
source: d6e920a0fe
review: export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
![La fenêtre d'export avec WAV sélectionné : étendue, queue et fichiers à gauche, format à droite, options de mixage en dessous](/assets/img/wiki/export.webp)

Tout ce qui sort de LYNX SHARE passe par `Fichier › Exporter`. Les formats audio (WAV, MP3, OGG, FLAC, AIFF et M4A) partagent une seule fenêtre d'export. Le MIDI, les projets FL Studio, les sets Ableton Live, les fichiers DAWproject et les projets zippés ont leurs propres entrées dans le même menu. Le format `MID` de la fenêtre d'export écrit les notes dans un fichier MIDI, seul ou à côté de l'audio (`Enregistrer aussi`), et `Fichier › Exporter › Fichier MIDI...` ouvre la fenêtre avec `MID` choisi.

## Exporter le morceau en WAV

1. Choisissez `Fichier › Exporter › Fichier Wave...`.
2. Laissez `Plage` sur `Morceau (Playlist)` et `Fichiers` sur `Un fichier (le mixage)`.
3. Choisissez une `Résolution` : 16 bits, 24 bits ou 32 bits (flottant).
4. Réglez `Queue` sur `Laisser le reste` pour que les réverbs et les release s'éteignent après la dernière mesure.
5. Cliquez sur `Exporter...`, choisissez un nom et un dossier, puis attendez le rendu.
6. Une fois terminé, LYNX SHARE indique où est allé le fichier et son niveau de crête.

`Ctrl+R` ouvre la fenêtre avec le dernier format exporté. `Ctrl+Shift+R` l'ouvre sur MP3.

## Que faut-il rendre

| Réglage | Ce qu'il fait |
|---|---|
| `Plage` | `Morceau (Playlist)`, `Pattern actuel` ou `Sélection de la Playlist` |
| `Lecture` | Combien de fois l'étendue est jouée dans le fichier, de `Une fois` à 16 fois |
| `Queue` | `Couper le reste` s'arrête exactement à la fin. `Laisser le reste` laisse le son s'éteindre. `Replier le reste` mixe la queue au début, pour les boucles |
| `Queue maximale` | 3, 6, 12 ou 30 secondes. La queue s'arrête plus tôt quand le son s'est éteint |
| `Fichiers` | Un fichier, ou des stems (voir plus bas) |

## Format de sortie

Les boutons choisissent le format. Le M4A n'est proposé que là où le système a un encodeur AAC : sous Windows et macOS, pas sous Linux. `Enregistrer aussi` écrit d'autres formats à partir du même rendu, avec le même nom.

| Format | Options |
|---|---|
| WAV | `Résolution` : 16 bits, 24 bits ou 32 bits (flottant). `Dither` : `Désactivé`, `TPDF` ou `TPDF + noise shaping` |
| MP3 | `Débit`, constant |
| OGG | Débit |
| FLAC | `Résolution`, `Compression` de `0 (la plus rapide)` à `8 (le plus petit)`, `Dither`. Sans perte à tous les niveaux |
| AIFF | `Résolution` : 16 bits ou 24 bits. `Dither` |
| M4A | `Débit` : 96, 128, 160 ou 192 kbps. AAC, écrit par l'encodeur du système |

`Fréq. d'échantillonnage` et `Canaux` valent pour tous les formats. `Canaux` vaut `Stéréo`, `Mono (deux côtés mixés)`, `Mono (gauche seul)` ou `Mono (droite seul)`.

## Options de mixage

| Réglage | Ce qu'il fait |
|---|---|
| `Normaliser (crête à 0 dB)` | Monte ou baisse tout le fichier pour que sa crête la plus forte atteigne la pleine échelle |
| `Effets du Master` | Désactivé : les effets de l'insert Master sont contournés |
| `Effets des pistes` | Désactivé : les effets des autres inserts sont contournés |
| `HQ pour tous les plugins` | Les plugins utilisent leur qualité de rendu. Désactivé : l'export utilise la qualité de lecture |
| `Préchauffage des plugins` | Les plugins tiers traitent un instant de silence avant le début de l'export |
| `Désactiver la polyphonie max.` | Lève la limite de voix des canaux, pour qu'aucune note ne soit coupée |
| `Retirer le silence de compensation` | Retire le silence que la compensation de latence des plugins ajoute au début |
| `Informations de tempo`, `Marqueurs de boucle`, `Marqueurs de la playlist` | WAV uniquement : stockent dans le fichier le tempo, la boucle et les marqueurs de la Playlist |
| `Afficher le(s) fichier(s) à la fin` | Ouvre le gestionnaire de fichiers sur le résultat |

## Qualité d'export : ce qui peut sonner autrement qu'en lecture

Un export fait son rendu plus vite que le temps réel et, avec `HQ pour tous les plugins` activé (par défaut), certains plugins intégrés passent à un mode de rendu plus fin, comme dans FL Studio. Le fichier peut alors différer un peu de ce que vous avez entendu en lecture. Voici ceux qui changent :

| Plugin | Dans l'export |
|---|---|
| Sampler, clips audio, Slicex | Interpolation sinc sur 32 points au lieu du réglage `Qualité de rééchantillonnage` (24 points par défaut) |
| Sytrus (aussi dans Vocodex) | Le suréchantillonnage de rendu du patch et des tables plus fines : la plupart des patchs tournent suréchantillonnés 8 fois |
| 3x Osc | Le rendu HQ de FL Studio : les oscillateurs anti-repliement rendent plusieurs copies décalées en phase |
| Fruity Granulizer | Sinc sur 32 points au lieu de 24 |
| Wave Traveller | Un sinc à 256 coefficients au lieu d'une courbe à 6 points |
| Ogun | Qualité 4, quel que soit le réglage du patch |
| Love Philter | Suréchantillonné deux fois, avec des pas plus fins |
| Fast Dist, la distorsion de Fruit Kick, Fruity WaveShaper | La courbe de mise en forme interpolée ; l'option HQ de WaveShaper est forcée |

Avec `HQ pour tous les plugins` désactivé, l'export utilise la qualité de lecture de tous ces plugins, donc le fichier correspond à ce que vous avez entendu. Un export en temps réel (via le matériel) joue toujours avec la qualité de lecture.

Certaines choses changent dans chaque export, quel que soit `HQ pour tous les plugins` :

- Sawer, SimSynth, Drumaxx et PoiZone font leur rendu par pas propres à FL Studio, d'un tick du PPQ du projet, comme le rendu de FL Studio. En lecture, ils suivent le tampon audio.
- LYNX SoundFont et l'audio de la vidéo attendent que leurs fichiers aient fini de charger, pour que rien ne manque au début.
- Les samplers qui gardent leur hauteur quand ils sont étirés reçoivent un pitch shifter pour toutes les voix à la fois, pour qu'aucune note ne démarre en retard.

## Dither

`Dither` ajoute un bruit minime avant que les échantillons soient arrondis à 16 ou 24 bits. Il transforme l'erreur d'arrondi, qui suivrait la musique et peut sonner comme un grésillement granuleux sur les fondus doux, en un souffle constant bien en dessous de la musique.

| Choix | Effet |
|---|---|
| `Désactivé` | Les échantillons sont seulement arrondis. Choisissez-le quand le fichier passe ensuite dans un autre programme qui travaille avec une résolution plus élevée |
| `TPDF` | Un bruit triangulaire de ±1 pas du dernier bit, le dither standard. Le souffle est plat sur tout le spectre |
| `TPDF + noise shaping` | Le même bruit, avec l'erreur d'arrondi repoussée vers les fréquences les plus hautes, où l'oreille est la moins sensible. C'est le choix par défaut |

Le dither ne s'applique qu'aux WAV, FLAC et AIFF 16 et 24 bits. Les fichiers 32 bits flottants gardent chaque valeur exacte, et les encodeurs MP3, OGG et M4A font leur propre arrondi. Le bruit du dither démarre toujours de la même façon, donc deux exports du même morceau sont identiques.

## Qualité du rééchantillonnage

Un sample joué à une autre hauteur, ou à une fréquence d'échantillonnage différente de la sienne, doit être lu entre ses valeurs stockées. `Réglages › Audio › Qualité de rééchantillonnage` choisit comment, comme le réglage de FL Studio : `Linéaire 2 points` et `Hermite 6 points` sont les moins coûteux, les choix `sinc` sont plus propres et, plus il y a de points, moins il y a de repliement dans les aigus mais plus le CPU travaille. Le choix par défaut, sinc sur 24 points, est celui de FL Studio. À partir de 64 points, le coût CPU augmente beaucoup en lecture.

Le réglage concerne la lecture. Avec `HQ pour tous les plugins` activé, un export utilise un sinc sur 32 points, comme le rendu de FL Studio. Désactivé, l'export utilise le réglage.

## Stems et pistes

![La fenêtre d'export réglée sur FLAC avec un fichier par insert du Mixer, neuf fichiers au total](/assets/img/wiki/export-flac-stems.webp)

`Fichiers` a trois modes de stems :

- `Un par insert du Mixer (stems)` : un fichier pour chaque insert qui reçoit du son.
- `Un par canal (stems)` : un fichier pour chaque canal qui joue.
- `Un par canal, instruments seuls (sans envois ni bus)`.

Cochez `Et le mixage complet` pour obtenir le mixage à côté des stems. La ligne en bas indique combien de fichiers seront écrits.

Quand le morceau a des sections dans la piste des sections, `Un fichier par section` le découpe aux sections et nomme chaque fichier d'après sa section. Avec les stems, chaque section a son propre jeu. Le bouton à côté (`Tous` au départ) ouvre la liste des sections : décochez celles dont vous ne voulez pas de fichier. Les coches sont enregistrées avec le projet. Pour choisir les noms vous-même, mettez `$section` dans le nom du fichier : `$section` seul donne `Rain.wav` et `Door.wav`, et une deuxième section nommée Rain devient `Rain 2.wav`. Si `Vidéo (MP4)` est coché, chaque section reçoit aussi sa propre vidéo. Une section sans clip vidéo n'en reçoit pas, et le message de fin la nomme. Avec `Queue` sur `Laisser le reste`, le son d'une section résonne au-delà de sa fin, et sa vidéo continue aussi longtemps, jusque dans l'image de la section suivante. Choisissez `Couper le reste` pour une vidéo qui s'arrête exactement avec sa section.

`Fichier › Exporter › Toutes les pistes de la Playlist` et `Tous les groupes de pistes de la Playlist` écrivent un fichier par piste ou par groupe de la Playlist. Dans le menu du Mixer, `Enregistrement sur disque › Rendre les pistes armées en fichier(s) WAV...` (`Alt+R`) ouvre la fenêtre d'export pour les seuls inserts armés.

## Convertir beaucoup de fichiers à la fois

`Outils › Convertir des fichiers audio...` convertit des fichiers audio ou des dossiers entiers en WAV, AIFF, FLAC, MP3, OGG ou M4A, sans projet. M4A n'est disponible que sous Windows et macOS.

1. Déposez des fichiers ou des dossiers sur la fenêtre, ou utilisez `Ajouter des fichiers...`.
2. Choisissez le format sous `Convertir en`, puis si les nouveaux fichiers vont `À côté de chaque fichier source` ou `Dans un seul dossier`.
3. Cliquez sur `Convertir`.

Les fichiers source ne sont jamais modifiés, et aucun fichier existant n'est remplacé : sous `Si le nom est pris`, vous choisissez entre `Ajouter un numéro` et `Sauter le fichier`. `Garder tags, marqueurs et boucles` les emporte quand le nouveau format peut les contenir. `Niveau`, `Silence aux extrémités` et `Fondus entrée/sortie` ne changent rien tant que vous ne les réglez pas.

Si un fichier ne peut pas être converti, la liste dit pourquoi. Dans le Browser, faites un clic droit sur un fichier ou un dossier et choisissez `Convertir...`.

## Autres entrées du menu Export

| Commande | Touche | Ce qu'elle fait |
|---|---|---|
| `Fichier MIDI...` | `Ctrl+Shift+M` | Écrit les notes dans un fichier MIDI standard (`.mid`) |
| `Masteriser...` | `Ctrl+Alt+M` | Rend le projet et le masterise vers une cible de loudness en LUFS, sur votre ordinateur |
| `Paquet de loops zippé...` | aucune | Le projet et tous les samples qu'il utilise dans un seul `.zip`, comme le paquet de boucles zippé de FL Studio |
| `Fichiers de données du projet...` | aucune | Copie tous les fichiers utilisés par le projet dans un dossier que vous choisissez ; le projet continue d'utiliser ses propres fichiers |
| `Projet FL Studio...` | aucune | Un `.flp`, ou un paquet de boucles zippé avec tous les samples |
| `Set Ableton Live (.als)...` | aucune | Un set pour Live 12 ou Live 11 |
| `DAWproject (.dawproject)...` | aucune | Un projet pour Bitwig Studio, Studio One, Cubase et les autres applications qui lisent DAWproject |
| `Pour d'autres applications...` | aucune | Un dossier avec les stems, des fichiers MIDI, un set Live, un projet FL Studio, le mixdown et un README, zippé si vous le voulez |
| `Os du projet...` | aucune | Presets et partitions des canaux et des effets, dans un dossier |

## Exporter vers FL Studio, Ableton Live et DAWproject

Le `.flp` est un projet FL Studio 2026. Les samplers, clips audio, générateurs et effets propres à FL Studio, plugins tiers, patterns, la Playlist, le Mixer et l'automation passent avec leurs réglages. Pour ce que FL Studio n'a pas, vous choisissez entre `Les rendre en audio (même son)` et `Utiliser le plugin FL le plus proche (reste modifiable, peut sonner différemment)`. Avec le second choix, les instruments propres à LYNX sont laissés de côté. Les modulateurs qui suivent la position du morceau deviennent des clips d'automation : un LFO synchronisé devient le LFO de clip de FL Studio, et les pas, les sources aléatoires et les macros deviennent des points. Les suiveurs, les enveloppes, le keytrack et la vélocité sont laissés de côté. Un rapport liste ce qui a été rendu, remplacé ou laissé de côté. Les détails sont dans [Venir de FL Studio](/wiki/coming-from-fl-studio/).

Le `.als` contient une piste MIDI par canal, des pistes audio, des groupes, des retours, des envois, des racks et des Drum Racks, des plugins VST2 et VST3 avec leur état, des marqueurs, et l'automation du volume, du pan et du tempo. Les instruments et effets propres à LYNX SHARE ne sont pas convertis, mais leurs pistes et leurs notes sont conservées. Helix est l'exception : il devient le Wavetable de Live. L'automation des paramètres d'effets et les routages d'insert à insert sont abandonnés. Les détails sont dans [Venir d'Ableton Live](/wiki/coming-from-ableton/).

Le `.dawproject` contient les pistes, les dossiers, les clips, les notes, l'audio avec ses marqueurs de warp, l'automation, le tempo, les marqueurs, le mixer avec ses envois, et les plugins VST3, VST2 et CLAP avec leur état. Les instruments et effets propres à LYNX SHARE sont écrits de façon que LYNX SHARE puisse les rouvrir. La grille de clips, les autres arrangements et certains détails par note sont laissés de côté, et un rapport les liste.

`Fichier › Enregistrer une copie comme projet FL Studio Mobile (.flm)...` écrit un `.flm` pour FL Studio Mobile et copie les samples dans un dossier `<name> Samples` à côté. Avant d'enregistrer, une fenêtre liste ce que la copie perd, comme pour `Fichier › Enregistrer une copie pour un ancien LYNX...`. Le `.flm` garde les notes et les patterns (FL Studio Mobile a un pattern par piste), le tempo, les temps par mesure, la tonalité et le jeu d'accords, les niveaux, le panoramique, le mute et le solo du mixer et les envois vers des bus, les instruments propres à FL Studio Mobile (MiniSynth, SuperSaw, GMSynth et Transistor Bass, ainsi que le MiniSynth et le Transistor Bass de FL Studio), les samplers de batterie sous forme de drum kit, les Layers sous forme de rack à plusieurs instruments, chaque effet Pocket (FLM) avec son mix, et les clips audio avec leur niveau, panoramique, hauteur et inversion. Il écrit aussi le DW Sampler (avec ses zones) et 3x Osc, ainsi que des clips d'automation du niveau et du panoramique du mixer, des effets Pocket (FLM) et des valeurs propres au DW Sampler et à GMSynth. Les autres instruments (pour l'instant aussi le Slicer et le SoundFont Player de FL Studio Mobile) gardent leurs notes sur le MiniSynth de FL Studio Mobile, et les effets sans module FLM ainsi que l'automation d'autres cibles, comme les boutons propres aux synthés et les plugins tiers, sont laissés de côté ; tout est listé.

## Bon à savoir

- `Dither` est grisé pour le MP3, l'OGG, le M4A et le WAV 32 bits, et les options de tempo et de marqueurs sont grisées pour tous les formats sauf WAV.
- Avec `Sélection de la Playlist` et aucune sélection dans la Playlist, tout le morceau est rendu. La fenêtre vous prévient.
- Si l'insert Master est muet, la fenêtre prévient que le fichier sera silencieux.
- `Vidéo (MP4)` sous `Enregistrer aussi` n'apparaît que si le projet a une vidéo sur une piste activée, et il faut FFmpeg. Les pistes vidéo sont écrites comme la fenêtre vidéo les montre, avec le mix pour son : la piste du haut d'abord, du noir là où il n'y a pas de clip. Le son des fichiers vidéo eux-mêmes n'y est pas, comme pendant la lecture dans LYNX SHARE. Pour l'utiliser, faites un clic droit sur le clip et choisissez `Extraire le son vers un clip audio`. Avec `Morceau (Playlist)`, la vidéo continue jusqu'à la fin de son dernier clip, en silence une fois la musique terminée. Elle n'est pas écrite pour un seul pattern, des stems ou un export en temps réel ; la fenêtre le dit à côté de la case.
- `Rendre via le matériel en temps réel` n'apparaît que si le projet a un insert matériel actif. Cet export dure aussi longtemps que le morceau.
- Dépassements : les fichiers 16 et 24 bits et les MP3, OGG et M4A ramènent à la pleine échelle (0 dBFS) tout échantillon qui la dépasse, ce qui peut sonner dur. Un WAV 32 bits flottant garde les dépassements, on peut donc le baisser plus tard sans dommage. Voir [Marge et dépassements](/wiki/mixer/#headroom-and-overs).
- Tests de nullité : deux exports du même projet sont identiques, échantillon par échantillon. Fruity Reeverb 2 ajoute une constante de 10⁻²⁰ (environ −400 dB) dans son réservoir pour que sa queue ne ralentisse pas le CPU (nombres dénormalisés), donc dans une partie silencieuse un test de nullité contre un autre rendu peut montrer un résidu aussi faible. C'est bien en dessous de ce qu'un fichier peut contenir.
- Render to audio, qui convertit un insert en clip audio, joue environ 5 dB plus fort que l'insert qu'il remplace dans cette version.
- Pour déplacer un projet sur un autre ordinateur, `Fichier › Tout rassembler et enregistrer` copie dans le dossier du projet les samples et les enregistrements qui sont en dehors (`Fichier › Toujours rassembler et enregistrer` le fait à chaque enregistrement), et `Fichier › Exporter › Paquet de loops zippé...` met le projet et chaque fichier qu'il utilise dans un seul `.zip`.

## Voir aussi

- [Formats de fichiers](/wiki/file-formats/)
- [Ligne de commande](/wiki/command-line/)
- [Venir de FL Studio](/wiki/coming-from-fl-studio/)
- [Venir d'Ableton Live](/wiki/coming-from-ableton/)
- [Mixer](/wiki/mixer/)
