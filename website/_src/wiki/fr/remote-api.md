---
source: 55d17b6da5
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
L'API distante est une petite interface locale pour des scripts, des éditeurs et d'autres programmes. Avec elle, un programme de votre ordinateur peut lire le projet ouvert, lancer et arrêter la lecture, changer le tempo, et éditer les patterns, les canaux, les plugins et la Playlist. Elle est destinée aux personnes qui écrivent leurs propres outils. Vous n'en avez pas besoin pour faire de la musique.

Elle est désactivée par défaut, et ce n'est pas la même chose que les [liaisons de contrôleur](/wiki/midi-controllers/) qui relient un bouton à un contrôleur MIDI.

## L'activer

1. Ouvrez `Options › Réglages généraux...`.
2. Dans la section `Contrôle à distance`, cochez `Laisser d'autres applis de ce PC contrôler LYNX (API distante)`.
3. La ligne en dessous indique `Contrôle à distance actif — les clients locaux peuvent lire et modifier ce projet.`

Décochez la case pour l'arrêter. L'écoute se ferme alors et le fichier qui permet aux programmes de la trouver est supprimé. Un programme qui lance LYNX SHARE pour vous peut définir `LYNX_CONTROL_ENABLED=1` à la place.

## Ce qui la rend sûre

- Elle n'écoute que sur `127.0.0.1`, votre propre ordinateur. Rien sur le réseau ne peut l'atteindre. Voir [Confidentialité et mode hors ligne](/wiki/privacy-offline/).
- Un programme doit prouver qu'il connaît un secret que LYNX SHARE écrit dans un fichier privé du dossier des réglages (`control/connection.json`) à chaque démarrage de l'écoute. Seul votre propre utilisateur peut lire ce fichier. Traitez-le comme un mot de passe : ne le collez jamais dans un chat ni dans un prompt.
- Un programme qui édite le projet doit dire quel projet et quelle révision il a lus. Si vous avez changé quelque chose entre-temps, l'édition est refusée avec le code `changed` et rien n'est écrit.
- Les changements sont refusés pendant que vous enregistrez ou tenez la souris sur un contrôle. La plupart des éditions des patterns, des canaux, des plugins et de la Playlist demandent aussi que la lecture soit arrêtée.
- Chaque édition acceptée est une étape de l'[historique d'annulation](/wiki/undo-history/), vous pouvez donc l'annuler.

## Pour les développeurs

La description complète est dans [docs/REMOTE_CONTROL.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/REMOTE_CONTROL.md) : la poignée de main, chaque opération, les limites et les codes d'erreur. `examples/remote_control.py` dans le code source est un client qui n'utilise que la bibliothèque standard de Python. Par défaut, il ne lit que l'état.

## Voir aussi

- [Contrôleurs MIDI](/wiki/midi-controllers/)
- [Réglages](/wiki/settings/)
- [Ligne de commande](/wiki/command-line/)
