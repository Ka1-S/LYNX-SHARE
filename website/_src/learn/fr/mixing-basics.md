---
source: b00f9c203e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
## Le Mixer

![Le Mixer avec une tranche par piste](/assets/img/learn/mixing-basics-1.webp)

1. Ouvrez le Mixer avec `F9`. Chaque piste a une tranche : nom, pan, fader, muet, solo et vumètre.
2. La tranche Master, à gauche, est ce que vous entendez et ce que l'export écrit.

## Niveau et pan

![Un fader baissé](/assets/img/learn/mixing-basics-2.webp)

1. Faites glisser un fader pour régler le niveau de la piste. Réglez d'abord les niveaux, avant tout effet.
2. Le bouton au-dessus du fader place la piste à gauche ou à droite.

Quand vous placez un son dans le panoramique, son niveau change aussi un peu. Dans LYNX SHARE, comme dans FL Studio, une piste placée au centre joue à son niveau normal (0 dB). Plus vous tournez le bouton, plus le côté vers lequel vous tournez devient fort, jusqu'à 3 dB de plus tout au bord, tandis que l'autre côté s'efface jusqu'au silence. Un son placé complètement à gauche ou à droite est donc un peu plus fort que le même son au centre. Gardez-le en tête quand vous réglez les niveaux, et vérifiez de nouveau l'équilibre après avoir placé quelque chose très loin sur le côté.

C'est la loi de panoramique `Circulaire` de FL Studio. Les projets peuvent utiliser à la place la loi `Triangulaire`, où le côté le plus fort ne reçoit jamais de gain. Le choix se trouve dans `Options › Réglages du projet (tempo, signature rythmique)...`, sous `Loi de panoramique`. Un projet venu de FL Studio apporte son propre réglage.

## Muet, solo et le vumètre

![Solo sur une piste](/assets/img/learn/mixing-basics-3.webp)

1. Le bouton vert rend la piste muette ; cliquez dessus à nouveau pour la rétablir.
2. `S` met la piste en solo : vous n'entendez qu'elle. Cliquez à nouveau pour tout entendre.
3. Surveillez le vumètre du Master : gardez les pics les plus forts hors du rouge.

## Marge (headroom)

1. Dans LYNX SHARE, une piste ou le Master peut dépasser 0 dB sans dommage : le mixage est calculé avec bien plus de marge qu'un fichier n'en a.
2. Ce qui sort de LYNX SHARE a un plafond. La carte son et les exports 16 ou 24 bits, MP3, OGG et M4A ramènent à la pleine échelle chaque échantillon qui la dépasse. Il n'y a pas de soft clipper sur le Master, donc les dépassements sonnent durs. Un WAV 32 bits flottant les conserve.
3. Gardez quelques dB de marge : baissez les faders plutôt que de pousser le Master, ou mettez un limiteur en dernier sur le Master.

Voir aussi [Mixer](/wiki/mixer/).
