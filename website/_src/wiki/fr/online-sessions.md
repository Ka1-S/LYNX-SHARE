---
source: 7a067620a3
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Il y a deux façons de travailler à plusieurs sur un projet, et les deux sont sous `Fichier › Session en ligne`. Un paquet est un fichier que vous envoyez à un ami, qui vous renvoie une partie. Il ne demande ni réseau, ni compte, ni serveur. Une session en direct relie tout le monde par internet via le relais LYNX SHARE, et chaque modification parvient à tous. Jusqu'à 4 personnes participent à un projet, vous compris.

## Envoyer un projet à un ami

![Envoyer le projet](/assets/img/wiki/session-send.webp)

1. Ouvrez le projet et choisissez `Fichier › Session en ligne › Envoyer le projet...`.
2. Saisissez votre nom et celui de votre ami.
3. Choisissez ce que votre ami garde à la fin de la session : `Seulement sa propre partie (recommandé)` ou `Une copie complète du projet`.
4. Enregistrez le fichier `.lynxpack`.
5. Envoyez le fichier comme vous voulez : e-mail, dossier partagé, clé USB.

Le paquet contient le projet, tous les samples et enregistrements qu'il utilise, et des rendus audio (« remplaçants ») des parties qui utilisent un plugin tiers. Votre ami entend ces parties sans posséder vos plugins.

## Enregistrer une partie et la renvoyer

L'ami fait ceci :

1. Ouvrez le `.lynxpack` avec `Fichier › Ouvrir...`. Un résumé indique qui l'a envoyé et quels inserts du Mixer et quelles pistes de Playlist sont à vous. Cliquez sur `Ouvrir`.
2. Ajoutez vos propres canaux, patterns et audio sur vos inserts et vos pistes de Playlist. Le matériel de l'hôte reste tel quel.
3. Choisissez `Fichier › Session en ligne › Renvoyer ma partie...` et envoyez le nouveau paquet à l'hôte.

Chaque invité reçoit une couleur, 20 inserts du Mixer et 16 pistes de Playlist.

## Fusionner une partie

L'hôte fait ceci :

1. Ouvrez le projet qui a été envoyé.
2. Choisissez `Fichier › Session en ligne › Fusionner une partie...` et sélectionnez le paquet que votre ami a renvoyé.
3. Les canaux, patterns, notes, clips et inserts de l'ami sont ajoutés dans sa couleur. Rien de ce qui est à vous n'est modifié.

La fusion compte pour une seule étape d'annulation. Une partie plus récente du même ami remplace la précédente.

## Démarrer ou rejoindre une session en direct

![Démarrer une session en direct](/assets/img/wiki/session-start.webp)

L'hôte démarre la session :

1. Ouvrez le projet et choisissez `Fichier › Session en ligne › Démarrer une session en direct...`.
2. Saisissez votre nom.
3. Sous `Les personnes invitées peuvent modifier`, choisissez `Seulement ses propres canaux, patterns, inserts et lignes (recommandé)` ou `Tout`. Sous `À la fin de la session, les personnes invitées gardent`, choisissez leur propre partie ou une copie complète.
4. Cliquez sur `Début`, puis copiez le code d'invitation et envoyez-le à 3 personnes au plus.
5. Quand quelqu'un demande à rejoindre, cliquez sur `Faire entrer`.

Un invité rejoint la session :

1. Choisissez `Fichier › Session en ligne › Rejoindre une session en direct...`.
2. Saisissez votre nom, collez le code d'invitation et cliquez sur `Rejoindre`.
3. Attendez que l'hôte vous fasse entrer. Le projet de l'hôte s'ouvre.

## Pendant une session en direct

![Chat de la session](/assets/img/wiki/session-chat.webp)

Le menu `Fichier › Session en ligne` contient ces commandes tant qu'une session est en cours :

| Commande | Ce qu'elle fait |
|---|---|
| `Chat de la session...` | Ouvre le chat. L'entrée de menu affiche le nombre de messages non lus |
| `Suivre le transport de l'hôte` | Pour les invités : la lecture, l'arrêt et la position suivent l'hôte |
| `Personnes et autorisations...` | Pour l'hôte : ce que chaque personne peut modifier, et ce que chacune garde à la fin |
| `Partager des plugins avec les personnes invitées...` | Pour l'hôte : lesquels de vos plugins les invités peuvent utiliser. L'élément de menu indique combien sont partagés |
| `Afficher le code d'invitation...` | Pour l'hôte : affiche de nouveau le code, avec un bouton `Copier` |
| `Mettre fin à la session en direct` | Pour l'hôte. Tout le monde part, et le code cesse de fonctionner |
| `Quitter la session en direct` | Pour un invité. Votre partie du projet reste chez vous |

Le chat garde les 300 derniers messages. Une personne qui arrive en retard, ou qui revient après une coupure de connexion, les reçoit de l'hôte. Le chat n'est pas enregistré avec le projet : il disparaît à la fin de la session, copiez donc avant ce que vous voulez garder.

Dans `Personnes et autorisations...`, chaque personne reçoit l'un de quatre rôles : `Ses propres canaux, patterns, inserts et lignes`, `Ses propres parties + tempo et réglages du projet`, `Tout` ou `Écoute seule (aucune modification)`. Retirer une autorisation ne supprime jamais rien. Le cinquième choix, `Retirer de la session`, sort la personne de la session. Par défaut, la session reçoit alors un nouveau code d'invitation pour les nouvelles arrivées, et ceux qui y sont encore continuent ; `Garder le même code` garde l'ancien.

### Limites du chat

`Chat de la session...` est un chat en texte simple pour les personnes de la session. Ses limites :

- Un message contient au plus 600 octets. Un texte plus long est coupé, jamais au milieu d'un caractère. Des lettres comme ä ou 例 prennent plus d'un octet, donc un message dans ces écritures contient moins de caractères.
- Les caractères de contrôle sont supprimés, et les espaces et lignes vides au début et à la fin sont retirés.
- Chaque ordinateur garde les 300 dernières lignes. Un invité qui arrive en retard reçoit les 60 plus récentes.
- Rien n'est enregistré. Le chat ne fait pas partie du projet, et il disparaît à la fin de la session ou quand vous partez. Copiez ce que vous voulez garder.
- Le message d'un invité va d'abord à l'hôte et revient à tout le monde dans l'ordre de l'hôte. Si vous n'êtes pas connecté, le chat indique que le message n'a pas été envoyé.

## Les plugins que les autres n'ont pas

Un canal ou un insert dont le plugin n'est pas installé sur votre ordinateur joue un remplaçant, et affiche un badge ambre `R` dans le Channel rack et le Mixer.

- Dans un paquet, les remplaçants sont des rendus audio faits à l'enregistrement du paquet. Ils suivent les clips que vous déplacez, mais pas les modifications des notes d'un plugin que vous n'avez pas. Demandez un nouveau paquet à son propriétaire.
- Dans une session en direct, les parties qui utilisent un plugin que quelqu'un n'a pas sont rendues par la personne qui l'a et diffusées aux autres sous forme d'audio.

## Partager vos plugins avec les invités

Dans une session en direct, l'hôte peut laisser les invités utiliser des plugins que seul l'hôte possède.

L'hôte fait ceci :

1. Choisissez `Fichier › Session en ligne › Partager des plugins avec les personnes invitées...`.
2. Cochez les plugins à partager. `Rechercher dans vos plugins` réduit la liste. Rien n'est partagé tant que vous ne l'avez pas coché.

Un invité fait ceci :

1. Ouvrez le menu de plugins d'un de vos canaux ou emplacements d'effet. Les plugins partagés viennent en premier, sous `Sur l'ordinateur de <host>`.
2. Choisissez-en un. Sa fenêtre liste les paramètres du plugin sous forme de curseurs, avec `Rechercher des paramètres`.
3. Ajoutez des notes et bougez les curseurs. La fenêtre affiche `Mise à jour...` pendant que l'ordinateur de l'hôte fait le rendu, puis `À jour`.

- Le plugin reste sur l'ordinateur de l'hôte et tourne sous la licence de l'hôte. LYNX SHARE n'envoie jamais le plugin, ses fichiers, ses presets ni sa licence.
- L'invité entend un rendu qui suit les notes et les valeurs après un court instant. Ce n'est pas joué en direct, et l'invité n'a pas la fenêtre propre du plugin.
- Quand l'hôte est absent, le dernier rendu est lu. Le partage s'arrête à la fin de la session, et le dernier rendu reste.
- Un invité avec le rôle `Écoute seule (aucune modification)` ne peut pas utiliser les plugins partagés.
- Certaines licences de plugin n'autorisent pas d'autres personnes à utiliser le plugin, même à distance. Vérifiez chaque licence avant de partager.

Coût et limites :

- L'ordinateur de l'hôte fait tout le travail. Il joue les notes de chaque invité dans le plugin partagé et fait le rendu du son, puis envoie l'audio à l'invité. Un hôte lent ou un plugin lourd ralentit le rendu pour tous ceux qui l'utilisent, et cela consomme du CPU chez l'hôte pendant que les invités éditent.
- Les mouvements de curseurs d'un invité sont regroupés et envoyés quelques fois par seconde, pas à chaque mouvement de souris. L'hôte accepte au plus 40 changements de paramètres par seconde de chaque invité, avec une courte rafale allant jusqu'à 120. Au-delà, les changements sont refusés jusqu'à ce que la réserve se reconstitue, donc un balayage très rapide peut arriver par paliers.
- L'hôte peut partager au plus 32 plugins à la fois. Un plugin liste au plus 1024 paramètres.
- Seuls les notes, l'automation et les valeurs de paramètres de 0 à 1 voyagent vers l'hôte. L'état enregistré du plugin, ses presets et ses fichiers, non.
- L'invité entend un rendu, donc un changement s'entend après un court instant. L'éditeur affiche `Joué par <host>`, et sa ligne d'état affiche `Mise à jour...` pendant que l'hôte fait le rendu.

## Ce qui passe par le réseau

Les paquets sont des fichiers. Rien n'est envoyé nulle part.

Une session en direct ne se connecte que pendant que vous y êtes. Tout passe par le relais `relay.lynx-share.com`, chiffré de bout en bout avec une clé issue du code d'invitation. Le relais transmet les données sans pouvoir les lire. Il voit votre adresse IP, quand vous étiez connecté et combien d'octets sont passés. Les autres personnes de la session voient votre nom, vos modifications, les samples que votre partie utilise et si vous lisez ou enregistrez. Elles ne voient pas votre adresse IP. Les détails sont dans la [politique de confidentialité](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Bon à savoir

- `Seulement sa propre partie` est une courtoisie entre musiciens, pas une protection contre la copie. Le paquet est un zip normal.
- Tous les participants d'une session devraient utiliser LYNX SHARE 0.1.33. Un invité en 0.1.32 peut rejoindre et modifier, mais il joue avec ses effets actifs un insert dont les effets sont désactivés, et il n'affiche ni les pistes épinglées ni les notes de pistes et d'inserts ; le côté en 0.1.33 affiche un avis invitant à mettre à jour. Dans une session hébergée en 0.1.32, l'interrupteur d'effets, les pistes épinglées et les notes d'un invité en 0.1.33 ne sont pas conservés. Un invité en 0.1.31.x garde en plus son propre tempo et ses propres réglages de projet, et l'hôte en est informé. Le résumé du paquet avertit quand les versions diffèrent.
- Pas encore partagés dans une session en direct : les VCA, le volume principal, les modulateurs, la grille de clips, les grooves, les snapshots de mixage et l'aspect du Master. Une modification de l'un d'eux reste sur votre ordinateur, et un message le dit la première fois.
- Un invité dont la connexion tombe se reconnecte tout seul et garde ses modifications.
- Si LYNX SHARE se ferme chez l'hôte pendant une session, le démarrage suivant propose de la reprendre, et les invités se reconnectent tout seuls.
- Si LYNX SHARE se ferme chez un invité pendant une session, le démarrage suivant demande s'il faut y retourner. `Y revenir` vous ramène en tant que la même personne, avec votre partie et tout ce que vous aviez modifié. Cela fonctionne pendant 12 heures.
- La version Linux peut héberger une session en direct depuis la 0.1.26.
- Dans une session en direct, annuler et rétablir ne ramènent que vos propres modifications.
- Toute personne qui a le code d'invitation peut demander à rejoindre, mais seulement après que l'hôte l'a fait entrer.
- En mode hors ligne (`Options › Réglages généraux...`, `Mode hors ligne`), LYNX SHARE ne se connecte pas : vous ne pouvez ni lancer ni rejoindre une session live. Envoyer un projet sous forme de paquet fonctionne toujours.

## Voir aussi

- [Ce que seul LYNX SHARE fait : les sessions en ligne](/why/#online)
- [Formats de fichiers](/wiki/file-formats/)
- [Plugins](/wiki/plugins/)
- [Annuler et historique](/wiki/undo-history/)
- [Dépannage](/wiki/troubleshooting/)
- [Plusieurs projets à la fois](/wiki/multi-window/)
