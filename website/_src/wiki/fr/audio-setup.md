---
source: 6da1c6e236
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
![La page Audio de la fenêtre Réglages, sans périphérique de sortie choisi pour l'instant](/assets/img/wiki/settings-audio.webp)

La page Audio de la fenêtre Réglages sert à choisir où va le son et d'où viennent les enregistrements. Ouvrez-la avec `Options › Réglages audio...`. L'assistant de configuration (`Options › Assistant de configuration (langue, audio, dossiers de plugins)...`) teste aussi la sortie audio.

## Faire sortir le son

1. Ouvrez `Options › Réglages audio...`.
2. Choisissez un `Pilote`. La note sous la liste dit à quoi sert ce pilote.
3. Choisissez un `Périphérique de sortie`.
4. Cliquez sur `Jouer un son de test`.
5. Lisez la section `État`. Elle indique le pilote actif, la fréquence d'échantillonnage et la latence de sortie, ou `Aucun périphérique audio ouvert : choisissez un périphérique de sortie.`

## Pilotes

La liste `Pilote` montre les types de pilotes de votre système.

| Système | Pilote | Ce qu'il fait |
|---|---|---|
| Windows | Windows Audio (shared) | Les autres programmes gardent leur son. Windows mixe tous les programmes par pas fixes, donc le tampon ne peut pas descendre sous ce pas |
| Windows | Windows Audio (shared, low-latency period) | Partagé, mais demande à Windows une période de mixage plus courte. Seuls certains pilotes le gèrent |
| Windows | Windows Audio (exclusive, lowest latency) | LYNX SHARE utilise seul le périphérique. Les autres programmes sont muets pendant la lecture |
| Windows | DirectSound (legacy) | Ancien chemin audio de Windows, à forte latence. Pour quand les autres échouent |
| Windows | ASIO | Pilotes à faible latence. Le pilote ASIO d'un fabricant fonctionne avec son propre périphérique |
| Windows | LYNX ASIO (built in) | Le pilote ASIO propre à LYNX SHARE, pour n'importe quel périphérique, en lecture comme en enregistrement. `Réglages du pilote...` choisit le mode partagé ou exclusif et les périphériques |
| macOS | Core Audio | L'audio du système, partagé avec les autres programmes |
| Linux | PipeWire (native) | LYNX SHARE parle directement à PipeWire. `System default` suit la sortie choisie dans les réglages sonores du système |
| Linux | JACK / PipeWire | Pour un serveur JACK en cours d'exécution, ou PipeWire avec `pipewire-jack` |
| Linux | ALSA | Parle à la carte son. `default` ou `pipewire` partagent le périphérique, un périphérique `hw:` réserve la carte à LYNX SHARE seul |

Sous Linux, le premier démarrage ouvre le premier de PipeWire, JACK et ALSA qui a des périphériques. Un choix enregistré est conservé.

`JACK / PipeWire` demande un serveur JACK en cours d'exécution (jackd ou jackdbus), ou PipeWire avec `pipewire-jack`. Choisissez `ALSA` et un périphérique `hw:` pour la latence la plus basse, directement vers la carte son. Le guide Linux, [docs/LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md), donne les détails : la configuration de la priorité temps réel, la note sur Flatpak (il n'a pas de client JACK autonome) et la façon dont LYNX SHARE apparaît dans les outils de PipeWire.

## Les réglages de la page

| Réglage | Ce qu'il fait |
|---|---|
| `Pilote` | Le type de pilote, parmi le tableau ci-dessus |
| `Périphérique de sortie` | Où joue le Master |
| `Périphérique d'entrée` | La source pour l'enregistrement audio et pour les entrées des inserts du Mixer. `(aucun)` par défaut |
| `Fréq. d'échantillonnage` | Les fréquences proposées par le périphérique |
| `Taille du tampon` | Les tailles proposées par le périphérique, chacune avec sa latence en millisecondes. Un petit tampon répond plus vite quand vous jouez. Un grand tampon laisse plus de marge au CPU, avec moins de craquements |
| `Réglages du pilote...` | Ouvre la fenêtre propre au pilote (pilotes ASIO) |
| `Jouer un son de test` | Joue un son de test sur le périphérique de sortie |
| `Enregistrer l'audio de l'entrée` | Enregistre les deux premiers canaux d'entrée dans un nouvel insert quand aucun insert n'est armé |
| `Format de fichier` | Les enregistrements sont en WAV 24 bits ou WAV 32 bits flottant, à la fréquence d'échantillonnage du périphérique |
| `Mesurer l'aller-retour` | Joue 8 clics de `Sortie du ping` vers `Entrée du ping` par un câble ou un loopback, et mesure le retard pour que les prises tombent là où vous avez joué. Si les clics reviennent trop faibles (une sortie casque presque entièrement baissée, par exemple), un bruit léger suit pendant 3 secondes et le retard est calculé à partir de ce bruit |
| `Mesurer à nouveau à chaque ouverture du périphérique` | Pour un loopback qui reste branché : l'aller-retour peut varier un peu à chaque démarrage d'un pilote, donc la mesure est refaite une seconde après l'ouverture du périphérique. Désactivé par défaut, car les clics sont joués sur la sortie du ping |
| `Ajustement fin (échantillons)` | Décale chaque nouvelle prise. Une valeur positive place la prise plus tôt dans la Playlist |
| `Piste du métronome` | La piste du Mixer par laquelle passe le métronome. `---` est le Master. Le clic n'est jamais dans un export |
| `Jouer les notes tronquées au transport` | Joue les notes qui traversent la position de départ |
| `Réinitialiser les plugins au transport` | Vide la queue des effets quand la lecture démarre ou saute |

## Render ahead

`Rendu anticipé (moins de CPU avec de petits tampons)` est activé par défaut. Il se trouve dans la section `CPU` de la page Audio, avec `Désactivation intelligente` et les options multithread. C'est un extra de LYNX SHARE, pas un réglage de FL Studio.

Un petit tampon est bon pour jouer, mais il laisse très peu de temps à l'ordinateur pour chaque morceau de son. Un projet lourd peut alors craquer, même si sa charge moyenne est faible. Render ahead donne plus de marge aux parties lentes.

Quand il est activé, les parties du projet que personne ne joue en direct sont rendues un peu plus tôt, sur un autre thread, et placées dans une file d'attente. Le callback audio, le code que le périphérique son appelle, n'a alors qu'à jouer la partie en direct et à mixer ce qui est prêt. Le son est identique bit pour bit à celui sans lui. Seul le moment où le travail est fait change.

Certaines choses restent toujours en temps réel, pour que vous les entendiez tout de suite :

- les inserts avec une entrée audio, une sortie matérielle ou un insert matériel, et les inserts qui enregistrent
- les canaux que vous jouez : les canaux sélectionnés, les notes d'un clavier MIDI, tout ce que vous venez de jouer
- le Master et tout ce que les parties en direct alimentent, comme les envois
- le métronome et les fenêtres de plugins qui affichent des vumètres en direct

Pour le reste, une modification faite pendant la lecture s'entend avec un peu de retard : un mouvement de bouton, un mouvement de fader, une note que vous éditez dans un pattern, ou la fenêtre propre d'un plugin. Au plus environ 25 ms. Tant que vous continuez de tourner un bouton, le retard se réduit à environ un tampon, et il remonte un quart de seconde après que vous vous arrêtez.

S'arrêter ou sauter dans le morceau jette ce qui avait été rendu en avance. Les exports hors ligne n'utilisent jamais render ahead.

Désactivez-le si vous avez besoin d'entendre une modification à l'instant même avec un grand tampon, ou si vous voulez tester quelque chose par rapport au chemin temps réel simple. Si votre projet tourne déjà bien à votre taille de tampon, vous ne verrez pas de différence.

Il n'y a pas encore d'indicateur à l'écran qui montre quand render ahead travaille.

## Quand il n'y a pas de son

- Regardez d'abord `État`. Si aucun périphérique n'est ouvert, choisissez un périphérique de sortie.
- Essayez un autre pilote. Sous Windows, `Windows Audio (partagé)` laisse les autres programmes garder leur son, et `DirectSound (ancien)` est là pour quand les autres échouent.
- Vérifiez le fader Master dans le [Mixer](/wiki/mixer/) et le bouton `MASTER` de la barre d'outils.
- En mode Pattern, seul le pattern actuel est lu. S'il est vide, vous n'entendez rien. Appuyez sur `L` pour le mode Song.
- Sous Linux, si le son craque, `État` indique si le thread audio a obtenu la priorité temps réel. La page [Dépannage](/wiki/troubleshooting/) donne le correctif.

## Si le périphérique audio s'arrête

Une interface audio peut disparaître en pleine session : un câble USB se débranche, un pilote redémarre ou le système retire le périphérique. LYNX SHARE surveille cela et ne vous laisse pas deviner.

Voici ce qui se passe :

1. LYNX SHARE affiche un avis, `The audio device {name} stopped`, avec le nom du périphérique.
2. Si vous enregistriez, l'enregistrement s'arrête et la prise est conservée. L'avis le dit : `Recording stopped and the take is kept.` Ce qui était arrivé dans le fichier avant la disparition du périphérique se trouve dans la prise.
3. Le système peut entre-temps basculer sur sa sortie par défaut. LYNX SHARE ne le prend pas pour votre choix.
4. Quand le périphérique est de nouveau listé, LYNX SHARE le rouvre avec le pilote, la fréquence d'échantillonnage et la taille de tampon qu'il avait. Il essaie environ toutes les 2 secondes et abandonne après environ 20 secondes. Un second avis indique `{name} is back: LYNX SHARE uses it again`.

Si vous choisissez vous-même un autre périphérique dans `Options › Réglages audio...` pendant que le premier est absent, ce choix reste. LYNX SHARE ne revient pas en arrière tout seul.

S'il ne se rouvre pas tout seul :

- Vérifiez que le périphérique apparaît dans `Périphérique de sortie`. Choisissez-le de nouveau et cliquez sur `Jouer un son de test`.
- Essayez le câble et un autre port USB, puis `Actualiser la liste des périphériques` sur la page MIDI pour le matériel MIDI.
- Avec un pilote qui a besoin d'un redémarrage (après une mise à jour, par exemple), choisissez de nouveau le périphérique après avoir redémarré le pilote ou l'ordinateur.

Les périphériques MIDI suivent la même idée. Un clavier que vous branchez plus tard apparaît dans la liste `Périphériques d'entrée` sans redémarrage.

Si LYNX SHARE se termine pendant l'ouverture d'un périphérique, par exemple parce que le pilote se bloque, le démarrage suivant le signale après le message sur la fin inattendue : `It stopped while the audio device {name} was opening, so LYNX SHARE started with the default device this time.` Choisissez de nouveau le périphérique dans `Options › Réglages audio...` quand son pilote fonctionne. [Dépannage](/wiki/troubleshooting/) en dit plus.

## À savoir

- ASIO n'existe que sous Windows.
- Avec `Windows Audio (partagé)`, le plus petit tampon est le pas de mixage du système. La note sous la liste `Pilote` donne la valeur pour votre périphérique. Pour une latence plus basse, utilisez le mode exclusif ou un pilote ASIO.
- Avec PipeWire, le tampon va de 32 à 2048 échantillons et la fréquence d'échantillonnage de 44,1 à 192 kHz. Si PipeWire garde sa propre fréquence, il rééchantillonne le flux de LYNX SHARE.
- Avec PipeWire, quand un périphérique nommé est débranché, LYNX SHARE revient sur `System default` et garde la taille du tampon.
- Si PipeWire ouvre le périphérique mais ne demande jamais d'audio à LYNX SHARE, un message le signale au bout d'une seconde et demie. Cela arrive quand aucun gestionnaire de session (WirePlumber) ne tourne pour connecter les flux. Démarrez-le, par exemple avec `systemctl --user start wireplumber`, ou choisissez ALSA.
- `État` montre aussi la charge CPU audio et compte les coupures (underruns du tampon). Avec une entrée ouverte, il montre la latence d'entrée et l'aller-retour : la valeur mesurée quand `Mesurer l'aller-retour` a un résultat pour cette configuration, sinon les chiffres du pilote.
- Les pilotes annoncent souvent moins de retard qu'il n'y en a vraiment. ASIO4ALL avec une interface USB en omet environ 4 ms, et `Windows Audio (partagé)` peut en omettre bien plus. Sans mesure, les prises tombent alors d'autant trop tard. Mesurez l'aller-retour une fois par pilote, périphérique, fréquence d'échantillonnage et taille de buffer, avec un câble ou un loopback d'une sortie vers une entrée. Sans loopback, rien ne peut le mesurer, et les chiffres du pilote sont utilisés.
- ASIO4ALL garde son choix de périphériques pour chaque programme. Si LYNX SHARE reste muet avec ASIO4ALL, cliquez sur `Réglages du pilote...` et activez-y votre interface.
- Sur un Mac, pour enregistrer depuis un périphérique et écouter sur un autre (par exemple un micro USB et les haut-parleurs intégrés), réunissez-les dans Configuration audio et MIDI : "+" › "Créer un périphérique agrégé", cochez les deux périphériques et activez "Correction de la dérive" pour celui qui n'est pas la source d'horloge. Choisissez ensuite le périphérique agrégé comme `Périphérique de sortie` et `Périphérique d'entrée`. Deux périphériques séparés gardent chacun leur horloge et, sur une longue prise, ils dérivent l'un par rapport à l'autre, ce qui peut produire des clics.
- Les casques et enceintes Bluetooth ajoutent leur propre retard, souvent de 100 à 300 ms, que le pilote ne signale pas, et beaucoup de casques passent en mode basse qualité tant que leur micro est ouvert. Enregistrez et jouez en direct avec un casque filaire ou la sortie de votre interface ; le Bluetooth convient pour réécouter.
- Vous pouvez lister les pilotes et les périphériques sans ouvrir la fenêtre. Voyez `--devices` dans [Ligne de commande](/wiki/command-line/).

## Si vous venez de FL Studio : ses options de tampon

Les réglages audio de FL Studio ont quatre options de tampon. LYNX SHARE n'en a aucune, pour ces raisons :

| FL Studio | Dans LYNX SHARE |
|---|---|
| `Mix in buffer switch` (ASIO) | Toujours actif : LYNX SHARE mixe à l'intérieur du changement de tampon du pilote |
| `Triple buffer` (ASIO) | Utilisez `Rendu anticipé (moins de CPU avec de petits tampons)` (actif par défaut) ou un tampon plus grand. Les deux évitent les clics près du maximum de CPU |
| `Use hardware buffer` (Primary Sound Driver) | Windows ne mixe plus DirectSound dans le matériel depuis Vista |
| `Use 32-bit buffer` (Primary Sound Driver) | `Windows Audio` et ASIO tournent déjà en 32 bits flottants. `DirectSound (ancien)` reste en 16 bits |

## Voir aussi

- [Réglages](/wiki/settings/)
- [Enregistrement](/wiki/recording/)
- [Contrôleurs MIDI](/wiki/midi-controllers/)
- [Dépannage](/wiki/troubleshooting/)
- [Conseils de performance](/wiki/performance-tips/)
- [Envoyer vers du matériel externe](/wiki/hardware-outputs/)
