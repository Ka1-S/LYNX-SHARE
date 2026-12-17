---
source: bdb709abb4
review: machine-translated, native review due in 0.1.36 (round 190xn)
---
Chaque titre ci-dessous est un problème. Si le vôtre n'y figure pas, signalez-le comme décrit à la fin.

## Démarrer le programme

### Windows : SmartScreen avertit au premier lancement

L'exécutable n'est pas encore signé : SmartScreen peut donc afficher un avertissement la première fois que vous le lancez.

1. Cliquez sur `More info`.
2. Cliquez sur `Run anyway`.

L'installateur ne demande pas de droits administrateur.

### macOS : « ne peut pas être ouverte »

L'app n'est pas notariée par Apple et n'a pas de signature Developer ID : le premier lancement demande donc une étape de plus.

1. Glissez LYNX SHARE dans `Applications`.
2. Faites un clic droit (Control-clic) dessus et choisissez `Ouvrir`.
3. Cliquez de nouveau sur `Ouvrir`.

Sous macOS 15 Sequoia ou plus récent, essayez de l'ouvrir une fois, puis allez dans `System Settings › Privacy & Security` et cliquez sur `Open Anyway`. Ou, dans le Terminal :

```
xattr -dr com.apple.quarantine /Applications/LYNX.app
```

macOS demande l'accès au microphone la première fois que vous enregistrez.

### Linux : l'AppImage ne démarre pas

LYNX SHARE demande un système x86_64 avec glibc 2.35 ou plus récente (Ubuntu 22.04, Debian 12, Fedora 36, Arch ou Manjaro à jour) et X11 ou XWayland.

1. Rendez le fichier exécutable et lancez-le, avec les deux commandes ci-dessous.
2. S'il ne démarre toujours pas, installez libfuse2. Le paquet s'appelle `libfuse2` sur Ubuntu 22.04, `libfuse2t64` sur Ubuntu 24.04, `fuse2` sur Arch et `fuse-libs` sur Fedora.
3. Si vous préférez ne pas l'installer, téléchargez plutôt le `.tar.gz`, extrayez-le et lancez `./install.sh`.

```
chmod +x LYNX-*.AppImage
./LYNX-*.AppImage
```

`./install.sh` installe LYNX SHARE pour votre utilisateur sous `~/.local`, avec une entrée de menu. `./install.sh --uninstall` le supprime.

### LYNX SHARE ne finit pas de démarrer

Si un démarrage s'arrête avant que la fenêtre soit prête (un plantage, un blocage, ou le système a mis fin au programme), le démarrage suivant est un **démarrage sécurisé**. LYNX SHARE le fait tout seul. Vous n'avez rien à faire, et le démarrage après le démarrage sécurisé est un démarrage normal.

Un démarrage sécurisé saute ce qu'un démarrage lit de la dernière session et de vos plugins :

- le projet de démarrage : un projet par défaut vide s'ouvre à la place. Un fichier que vous avez donné sur la ligne de commande s'ouvre sans ses plugins tiers ;
- la page de démarrage ;
- la position et la taille enregistrées de la fenêtre principale, et la disposition des panneaux. Les deux fichiers sont conservés, renommés `main-window (before safe start).txt` et `workspace (before safe start).txt` dans le [dossier des réglages](/wiki/install/), et ne sont pas lus ;
- l'analyse des plugins au démarrage, et le chargement des plugins LV2 dans le programme.

Une notification nommée `Démarrage sécurisé` l'indique. Vos projets et vos autres réglages ne sont pas touchés.

Si vous voulez un démarrage sécurisé exprès, par exemple pour trouver quel plugin arrête un démarrage, lancez :

```
LYNX.exe --safe-mode
```

L'option est la même sur tous les systèmes. Voir [Ligne de commande](/wiki/command-line/).

### Le démarrage sécurisé ne finit pas non plus

Si un démarrage sécurisé s'arrête aussi trop tôt, le suivant est un **démarrage propre**. LYNX SHARE déplace les fichiers de réglages dans un dossier nommé `Settings before the clean start <date>` à l'intérieur du dossier des réglages, et démarre comme sur un nouvel ordinateur. Rien n'est supprimé. Votre langue, la configuration terminée, l'historique des plantages, vos sauvegardes et vos projets restent où ils étaient.

Le message indique que les deux derniers démarrages ne se sont pas terminés. Pour trouver le fichier responsable, recopiez les fichiers depuis le nouveau dossier un par un et démarrez LYNX SHARE après chacun. Si un démarrage propre ne fonctionne toujours pas, [signalez-le](#report-a-problem) et joignez les fichiers de plantage.

### Un projet qui empêche LYNX SHARE de s'ouvrir

Si c'est un seul projet qui plante, utilisez `Fichier › Ouvrir sans plugins tiers...`. Chaque plugin garde ses réglages. Voir [Plugins](/wiki/plugins/).

## Son

### Pas de son, ou mauvais périphérique audio

1. Ouvrez `Options › Réglages audio...`.
2. Choisissez un pilote.
3. Choisissez un périphérique de sortie.

| Système | Pilotes |
|---|---|
| Windows | Windows Audio (WASAPI), DirectSound, ASIO et le pilote ASIO LYNX intégré |
| macOS | Core Audio |
| Linux | PipeWire (natif), JACK et ALSA. Au premier démarrage, LYNX SHARE ouvre le premier de ces pilotes qui a des périphériques |

ASIO est un modèle de pilote Windows et n'existe que sous Windows. `Options › Assistant de configuration (langue, audio, dossiers de plugins)...` teste aussi le périphérique audio. Voir [Configuration audio](/wiki/audio-setup/).

ASIO4ALL garde son propre choix de périphériques pour chaque programme, d'après le chemin du programme. Une nouvelle installation de LYNX SHARE, ou une nouvelle version dans un autre dossier, peut démarrer sur un périphérique choisi par ASIO4ALL lui-même, souvent pas votre interface. Si vous n'entendez rien avec ASIO4ALL, cliquez sur `Réglages du pilote...` et activez-y votre interface (et désactivez les autres périphériques).

### Linux : le son craque

Le thread audio devrait tourner avec une priorité temps réel.

1. Ouvrez `Options › Réglages audio...` et lisez `État`. Il indique si le thread a obtenu la priorité temps réel.
2. Si ce n'est pas le cas, installez rtkit (`sudo apt install rtkit`, `sudo dnf install rtkit` ou `sudo pacman -S rtkit`), ou ajoutez-vous au groupe `audio` avec une limite temps réel, comme dans les configurations JACK.
3. Fermez la session et rouvrez-la.

Les détails sont dans [LINUX.md](https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/LINUX.md).

### Le son craque ou saute

LYNX SHARE compte chaque coupure (buffer underrun) et dit pourquoi elle s'est produite. Pointez le compteur `CPU` dans la barre d'outils, ou ouvrez `Outils › Moniteur de performances des plugins...`. Un nombre rouge à côté du pourcentage de CPU est ce compte.

L'info-bulle nomme la cause de la dernière coupure :

| Cause | Ce que cela signifie | Que faire |
|---|---|---|
| Le traitement a pris plus longtemps que le tampon | Un bloc d'audio a pris plus de temps à calculer qu'il n'en dure. L'info-bulle nomme le canal ou l'effet le plus lent de ce bloc | Augmentez la taille du tampon dans `Options › Réglages audio...`, gelez ce canal, ou baissez la qualité du plugin |
| Le traitement a frôlé la limite du tampon | La charge était proche de 100 % autour de la coupure | Augmentez la taille du tampon, ou gelez les canaux les plus lourds |
| Latence du pilote ou du système | Le pilote ou le système était en retard alors que la charge restait faible. Aucun plugin n'en est la cause | Augmentez la taille du tampon, essayez un autre pilote (sous Windows, le pilote ASIO de l'interface), et sous Linux vérifiez la priorité temps réel (voir plus haut) |

Chaque coupure est aussi écrite dans `audio-glitches.log` dans le dossier des réglages, avec l'appareil, le tampon et les canaux les plus lourds.

## Plugins

### Un plugin plante

La plupart des plantages de plugin ne désactivent que ce plugin : un effet est contourné, un instrument devient muet, et LYNX SHARE et le projet continuent de fonctionner. Le message `Le plugin a planté` propose alors :

- `Recharger`, qui relance le plugin avec les réglages du dernier enregistrement ou de la dernière sauvegarde.
- `Toujours exécuter <plugin> dans un processus séparé`, qui le relance dans un processus à part, maintenant et dans tous les projets. Un plantage à cet endroit ne peut pas faire tomber LYNX SHARE. Un plugin dans un processus séparé ouvre sa fenêtre à part (il ne peut pas être ancré).

La fenêtre du plugin affiche les deux mêmes boutons à la place de son éditeur. `Options › Gestionnaire de plugins...` liste les plugins qui s'exécutent toujours dans un processus séparé dans sa colonne `Processus séparé` ; cliquez sur la case pour en activer ou désactiver un.

Pour exécuter chaque plugin dans son propre processus :

1. Ouvrez `Options › Réglages généraux...`.
2. Activez `Exécuter les plugins dans un processus séparé (protège LYNX SHARE des plantages)`.
3. Rouvrez le projet.

Un plugin qui a planté ou cessé de répondre dans son propre processus est coupé. Enregistrez le projet et rouvrez-le pour recharger le plugin. Voir [Plugins tiers](/wiki/plugins/).

### Un plugin n'est pas dans la liste

1. Choisissez `Options › Rechercher des plugins`.
2. S'il manque toujours, ouvrez `Options › Gestionnaire de plugins...`, cliquez sur `Dossiers de plugins...` et ajoutez le dossier du plugin.
3. Regardez l'onglet `En échec`. Un fichier de plugin qui échoue à l'analyse est ignoré. Sous Windows, la raison est dans `%APPDATA%\LYNX\scan-failures.log`.
4. Cliquez sur `Tout réanalyser...` pour réessayer les fichiers en échec.

### Un projet utilise un plugin qui n'est pas installé

Un effet est remplacé par un effet LYNX SHARE de même rôle, et ses réglages sont conservés dans le projet. `Aide › Fichiers manquants...` liste ce qui manque. Voir [Instruments et effets intégrés](/wiki/built-in/).

### La vidéo ne fonctionne pas sous Linux

Les pistes vidéo et `Export with video` demandent FFmpeg. LYNX SHARE indique comment l'installer.

## Rapports de plantage

![La question du rapport de plantage affichée au démarrage suivant, avec Send, Show what will be sent et Don't send](/assets/img/wiki/crash-report.webp)

Les rapports de plantage sont facultatifs. Après un plantage ou un blocage, le démarrage suivant demande s'il faut envoyer un rapport.

| Commande | Effet |
|---|---|
| `Afficher ce qui sera envoyé` | Montre le texte exact |
| `Signaler plutôt sur GitHub` | Ouvre le formulaire de ticket de GitHub, prérempli. Vous joignez les fichiers vous-même |
| `Ouvrir le dossier contenant le rapport` | Montre les fichiers du rapport sur votre ordinateur |
| `Include file names (projects, samples)` | Désactivé, seule l'extension de chaque fichier est envoyée |
| `Toujours envoyer sans demander` | Envoie les futurs rapports sans poser la question |

`Rapports de plantage` dans `Options › Réglages généraux...` règle `Ask` (par défaut), `Toujours envoyer` ou `Ne jamais envoyer`.

Un rapport contient la version de LYNX SHARE, le système d'exploitation, le CPU, les cartes graphiques et leurs pilotes, la taille de l'écran, le pilote et le périphérique audio, le fichier de plantage ou de blocage, les 60 dernières étapes de la session et les noms et versions des plugins tiers qui étaient chargés.

Il ne contient ni audio, ni projets, ni samples, ni le nom de votre ordinateur, ni votre nom d'utilisateur. Le serveur ne stocke aucune adresse IP. Les identifiants envoyés sont listés dans `crash-reports\sent.log`, dans le dossier des réglages. Pour faire supprimer un rapport, ouvrez un ticket avec son identifiant. Le texte complet se trouve dans la [politique de confidentialité](https://github.com/Ka1-S/LYNX-SHARE/blob/main/PRIVACY.md).

## Signaler un problème

![La fenêtre Report a problem : une zone de description, une adresse e-mail facultative et le bouton Send](/assets/img/wiki/report-problem.webp)

1. Choisissez `Aide › Signaler un problème...`.
2. Décrivez ce qui s'est passé. L'adresse e-mail est facultative, pour le cas où vous voulez une réponse.
3. Laissez `Joindre les derniers fichiers de plantage / blocage et les étapes de cette session` cochée si le problème était un plantage.
4. Cliquez sur `Afficher ce qui sera envoyé` pour vérifier le texte.
5. Cliquez sur `Envoyer`. Rien n'est envoyé avant cela.

Vous pouvez aussi ouvrir un ticket sur [github.com/Ka1-S/LYNX-SHARE/issues](https://github.com/Ka1-S/LYNX-SHARE/issues).

## À savoir

- Après un plantage, des copies de sauvegarde de votre projet se trouvent dans le dossier de sauvegarde automatique de LYNX SHARE.
- Quand un plugin a participé au plantage, la question propose d'exécuter désormais ce plugin dans un processus séparé.
- Le dossier des réglages est `%APPDATA%\LYNX` sous Windows, `~/Library/Application Support/LYNX` sous macOS et `~/.config/LYNX` sous Linux.

## Voir aussi

- [Configuration audio](/wiki/audio-setup/)
- [Plugins tiers](/wiki/plugins/)
- [Installation](/wiki/install/)
- [FAQ](/faq/)
- [Protection contre les plantages](/why/#crash)
- [Conseils de performance](/wiki/performance-tips/)
- [Soutenir le projet](/wiki/support/)
