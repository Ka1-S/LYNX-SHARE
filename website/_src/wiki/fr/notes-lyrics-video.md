---
source: 34e958171d
review: machine-translated, native review due in 0.1.36 (round 190zc-D); export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE garde du texte et de l'image avec le morceau : vos notes, les paroles du morceau et une vidéo sur laquelle travailler. Tout est enregistré dans le projet.

## Notes

Ouvrez la fenêtre des notes depuis le menu `Vue`. La case en haut choisit à quoi les notes appartiennent : `Ce projet`, la piste sélectionnée de la Playlist, l'insert sélectionné du Mixer, le dernier marqueur à la tête de lecture ou avant, ou le clip sélectionné de la Playlist. Le texte suit la sélection, donc chaque piste, insert, marqueur et clip garde ses propres notes.

- `Ancrer` place la fenêtre à côté de la Playlist, et `Détacher` la rouvre dans sa propre fenêtre.
- Les notes du projet sont le même texte que le panneau des paroles et les commentaires du projet. Dans un `.flp`, ce sont les commentaires de FL Studio.

## Paroles

`Vue › Paroles` ouvre un panneau pour les paroles du morceau, avec des sections et un compte de mots. Dans la disposition Simple, le bouton `Paroles` de la barre de titre de la timeline l'ouvre. Gardez-le ouvert pendant l'enregistrement pour avoir les paroles sous les yeux.

## Vidéo

1. Choisissez `Fichier › Importer › Fichier vidéo...`. La vidéo va sur une piste vidéo de la Playlist.
2. Faites un clic droit sur l'en-tête de la piste vidéo et choisissez `Ouvrir la fenêtre vidéo`, ou choisissez `Fenêtre vidéo` dans le menu `Vue`. L'image joue en rythme avec le morceau et suit la position de lecture quand vous la faites glisser.
3. Faites un clic droit sur le clip vidéo pour `Extraire le son vers un clip audio`, ou faites glisser ses bords pour le rogner. `Alt` pendant le glissement sort de la grille des images.

Sous l'image se trouvent une image en arrière, lecture / arrêt et une image en avant, le timecode et le numéro de l'image. Les flèches gauche et droite se déplacent d'une image quand la fenêtre vidéo a le focus, et la barre d'espace lance la lecture comme dans la fenêtre principale. Le numéro compte les images depuis le début du morceau à la cadence du projet, même là où le timecode drop-frame saute des numéros.

Faites un clic droit dans la fenêtre vidéo pour `Conserver les proportions`, `Toujours au premier plan`, `Plein écran` et `Timecode incrusté`. La fenêtre revient à sa taille et à sa place quand vous rouvrez le projet.

L'import utilise les décodeurs du système sous Windows et macOS, et a besoin de FFmpeg sous Linux. Pour réécrire la vidéo avec votre mix, cochez `Vidéo (MP4)` sous `Enregistrer aussi` dans la fenêtre d'export. Cela demande FFmpeg sur tous les systèmes. Voir [Export](/wiki/exporting/) et [Dépannage](/wiki/troubleshooting/).

## Voir aussi

- [Dispositions](/wiki/layouts/)
- [Formats de fichiers](/wiki/file-formats/)
- [Venir de BandLab, FL Studio Mobile ou GarageBand](/wiki/coming-from-bandlab/)
