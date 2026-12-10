---
source: e5e47ce72e
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Un vumètre de fader montre la force d'un son à un instant donné. Pour juger un morceau entier, il faut aussi savoir quelle force il donne à l'écoute dans la durée. LYNX SHARE a les deux : les vumètres de crête du Mixer et un indicateur de sonie qui suit la norme utilisée par les radiodiffuseurs et les services de streaming (ITU-R BS.1770-4, comme dans l'EBU R 128).

## Les termes

| Nom | Ce que cela signifie |
|---|---|
| Crête (peak) | Le niveau le plus haut d'un seul échantillon. Les vumètres du Mixer l'affichent, avec une brève rétention et un voyant rouge d'écrêtage |
| True peak (dBTP) | Le niveau le plus haut que le son atteint entre les échantillons, trouvé avec un suréchantillonnage 4 fois. Il peut être plus haut que la crête d'échantillon, et c'est sur lui qu'un convertisseur ou un encodeur MP3 peut écrêter |
| LUFS | Unités de sonie, relatives à la pleine échelle. Le son est pondéré comme l'oreille l'entend, donc les basses comptent moins. Plus haut (plus près de 0) veut dire plus fort |
| Momentanée | Sonie sur les 0,4 dernières secondes |
| Court terme (`S`) | Sonie sur les 3 dernières secondes |
| Intégrée (`I`) | Sonie du morceau entier depuis la dernière réinitialisation. Le silence et les passages très faibles sont exclus |
| LRA | Plage de sonie : de combien la sonie bouge au fil du morceau, en LU. Un master pop plat a une petite plage, un mixage de film une grande |
| Corrélation | À quel point les côtés gauche et droit s'accordent : +1 est mono, 0 est large, en dessous de 0 les côtés sont en opposition de phase et une lecture mono perd du son |

## Mesurer le Master

1. Ouvrez `Options › Mixer` et activez `Mesure de sonie à côté du Master (LYNX)`. Il est aussi dans le menu du Mixer.
2. Jouez le morceau en entier, avec le Master hors du rouge.
3. Lisez `S`, `I` et `TP` dans le panneau à côté de la bande du Master. `S` est la sonie à court terme, `I` la sonie intégrée depuis la dernière réinitialisation et `TP` le true peak. Cliquez sur `Réinitialiser` pour recommencer.

Le panneau dessine des barres avec un trait en travers de la barre pour la sonie intégrée. Une valeur n'affiche rien tant que assez de son n'a pas été mesuré, au moins 3 secondes pour la valeur à court terme. L'indicateur est désactivé par défaut et ne coûte aucun CPU quand il est désactivé.

Le menu `Vue` du Mixer a aussi `Valeurs de crête sous les vumètres (LYNX)`, qui imprime la crête la plus haute sous chaque bande, et `Barres de corrélation (LYNX)`. `Alt+click` sur un vumètre efface d'un coup tous les voyants d'écrêtage et toutes les rétentions de crête.

## L'indicateur complet dans Apex Limiter

Cliquez sur `LUFS` dans Apex Limiter pour voir la sonie momentanée, à court terme et intégrée, la plage de sonie et la crête. Une liste `Cible de loudness` dessine un trait sur les barres. Ses choix sont `-23 LUFS`, `-18 LUFS`, `-16 LUFS`, `-14 LUFS`, `-11 LUFS` et `-9 LUFS`. Un interrupteur choisit entre crête d'échantillon et true peak, et `Réinitialiser` relance la mesure. Voir [Plugins](/wiki/plugins/).

## Viser quoi

| Où ça joue | Une cible courante |
|---|---|
| Services de streaming | Autour de -14 LUFS intégrés. Beaucoup d'entre eux baissent les morceaux plus forts jusqu'à ce niveau environ |
| Diffusion, TV et radio en Europe | -23 LUFS intégrés (EBU R 128) |
| Masters de club ou de téléchargement bien forts | -11 à -9 LUFS, ce qui laisse peu de dynamique |
| Tous | True peak sous -1 dBTP, pour que le fichier converti n'écrête pas |

Les cibles sont des repères, pas des lois. Les services diffèrent entre eux, et ils les changent. Vérifiez celle du service auquel vous livrez. Un nombre plus bas ne fait pas un morceau moins bon : si vous visez trop fort, vous perdez le punch, et le service le baisse de toute façon.

Pour atteindre une cible, mixez avec l'indicateur en marche, puis utilisez un limiteur ou `Fichier › Exporter › Masteriser...` (`Ctrl+Alt+M`). L'export Master propose `-9 LUFS`, `-11 LUFS`, `-14 LUFS`, `-16 LUFS` et `-23 LUFS`. Il garde les crêtes sous -1 dB true peak et vous dit ce qu'il a fait, par exemple `Mastered: -16 LUFS -> -14 LUFS, true peak -1.2 dBTP`.

## Voir aussi

- [Mixer](/wiki/mixer/)
- [Exporter](/wiki/exporting/)
- [Bases du mixage](/learn/mixing-basics/)
