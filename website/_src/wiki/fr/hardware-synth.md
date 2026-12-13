---
source: 0bccef2fdb
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Un canal `MIDI Out` ne fait pas de son lui-même. Il envoie du MIDI vers un clavier, un module de synthé ou une boîte à rythmes que vous branchez à l'ordinateur. LYNX SHARE envoie les notes au moment où vous les entendriez, si bien que le matériel reste en place avec le reste du morceau.

## Le mettre en place

1. Connectez le synthé. Ouvrez `Options › Réglages MIDI...` (`F10`). Sous `Périphériques de sortie`, votre appareil devrait être listé. Sinon, cliquez sur `Actualiser la liste des périphériques`. La page dit `Aucun périphérique de sortie MIDI trouvé.` quand rien n'est branché.
2. Donnez à l'appareil un numéro de `Port`, par exemple 1. Le numéro n'est qu'un nom qui relie les canaux aux appareils.
3. Dans le [Channel Rack](/wiki/channel-rack/), cliquez sur la case `+ ajouter un canal` et ajoutez `MIDI Out`. Il est dans le menu des instruments sous `MIDI`.
4. Ouvrez le canal. Réglez son `Port` sur le même numéro, et choisissez le canal MIDI que votre synthé écoute (1 à 16).
5. Écrivez des notes pour le canal dans le [Piano Roll](/wiki/piano-roll/), ou jouez-le. Le synthé les joue.

Un port peut avoir plusieurs appareils, et un appareil peut être joué par plusieurs canaux. Les plugins dont le port d'entrée MIDI porte le même numéro jouent aussi le canal.

## Ce que le canal envoie

La fenêtre montre 72 commandes sur 8 pages, 9 potards par page.

| Élément | Ce qu'il fait |
|---|---|
| Notes | Note on et note off. `Associer la couleur de la note au canal MIDI` envoie chaque note sur le canal de sa couleur |
| Patch et `Bank MSB / LSB` | Program change, avec un bank select facultatif d'abord |
| Commandes | Chaque potard envoie un contrôleur (CC), un RPN, un NRPN, un aftertouch de canal ou une note. Faites un clic droit sur un potard et choisissez `Configurer...` pour régler son `Type`, son `Contrôleur`, son `Étendue` et son `Canal forcé` |
| `Envoyer pan, volume et hauteur` | Le pan, le volume et la hauteur propres au canal sortent en CC 10, CC 7 et pitch bend |
| `Réinitialiser` | Envoie all controllers off (CC 121) et le reste de la réinitialisation |
| `Envoyer toutes les valeurs des contrôles maintenant` | Dans le menu `Options`. Renvoie la valeur de chaque commande active |

Les potards bougent avec les clips d'automation et les événements de pattern, comme n'importe quel autre potard. `Presets` charge et enregistre un ensemble de commandes sous forme de preset `.fst` de FL Studio. Vos propres presets sont sous `Mes presets`.

## Timing

LYNX SHARE calcule quand vous entendriez chaque note : le début du bloc, plus le tampon, plus la latence de sortie du périphérique audio, plus le retard des plugins qui précèdent. Il envoie le message à ce moment-là. Si le son de votre synthé passe aussi par le périphérique audio, les deux restent ensemble.

Les notes tenues quand vous arrêtez la lecture sont terminées, pour que rien ne reste coincé.

## Ce qui ne marche pas encore

- Les messages SysEx ne sont pas envoyés aux ports matériels.
- Sous Linux, un message peut partir avec quelques millisecondes de retard. C'est plus fiable avec la priorité temps réel réglée, comme dans [Configuration audio](/wiki/audio-setup/).
- Il n'y a pas d'instrument combiné qui envoie du MIDI à un synthé et ramène son audio avec compensation de retard. Branchez l'audio du synthé sur une entrée et utilisez-le sur un insert du Mixer, ou utilisez un [Hardware Insert](/wiki/hardware-outputs/).
- Le chemin a été testé sans vrai port, avec un substitut. Signalez-le s'il échoue avec votre appareil.

Pour synchroniser aussi l'horloge du synthé, voir [Synchroniser avec du matériel](/wiki/sync-with-hardware/).

## Voir aussi

- [Synchroniser avec du matériel](/wiki/sync-with-hardware/)
- [Contrôleurs MIDI](/wiki/midi-controllers/)
- [Channel Rack](/wiki/channel-rack/)
- [Envoyer vers du matériel externe](/wiki/hardware-outputs/)
