Translated from FAQ.md at commit 0e568bb380aa548b475a5309a880b070626c4f3e

# FAQ et dépannage de Stars Deluxe

Stars Deluxe est un projet de fan gratuit et non officiel : un émulateur 3DS modifié, basé sur Azahar,
qui fait tourner votre propre exemplaire de Pokémon Ultra Sun sur un seul écran 16:9, avec les menus
redessinés en HD. Il fonctionne sur Android, les Mac à puce Apple, Windows (version communautaire par
HXW) et iPhone / iPad (version communautaire par goldn3). Voici les questions que les joueurs posent le
plus souvent dans les salons d'aide du Discord, avec des réponses courtes. Toutes les étapes
d'installation sont dans [PLAYING.fr.md](PLAYING.fr.md) ; quand cette page et le guide ne disent pas la
même chose, c'est le guide qui a raison.

## 1. Obtenir les fichiers

**Stars Deluxe est-il fourni avec le jeu ?**
Non. Stars Deluxe ne contient aucun fichier de jeu et n'en fournit jamais, ni ne renvoie vers aucun. Il
vous faut votre propre **Pokémon Ultra Sun (USA)** et sa **mise à jour v1.2**, tous deux extraits et
déchiffrés depuis votre propre 3DS. Nous ne pouvons vous aider qu'avec des fichiers que vous avez
extraits vous-même.

**Comment obtenir mon jeu et la mise à jour v1.2 ?**
Extrayez-les de votre propre 3DS moddée avec GodMode9, en suivant le guide d'extraction (dumping) de
3ds.hacks.guide. Une cartouche comme une copie numérique (eShop) conviennent, tant qu'il s'agit de la
vôtre. Pour la mise à jour : si Ultra Sun est déjà en v1.2 sur votre 3DS, extrayez simplement la mise à
jour installée ; sinon, mettez d'abord le jeu à jour sur votre 3DS, puis extrayez-la. Copiez les deux
fichiers sur votre téléphone ou votre ordinateur (un lecteur de cartes SD fait l'affaire ; sur Android,
vous n'avez pas du tout besoin d'ordinateur).

**Je n'ai pas de 3DS. Est-ce que je peux quand même jouer ?**
Non, désolé. Stars Deluxe ne fonctionne qu'avec une copie extraite de votre propre 3DS, et nous ne
pouvons pas vous aider à obtenir le jeu d'une autre façon.

**Avec quels fichiers est-ce que je me retrouve ?**
- Le **jeu** : un fichier `.3ds` ou `.cci` pour une cartouche, ou un `.cia` pour une copie numérique. Il
  est gros, environ 3.6-4 GB.
- La **mise à jour v1.2** : toujours un `.cia`, d'environ 67 MB, en général avec "Update" et "v1.2" dans
  son nom.

Les deux doivent être déchiffrés.

**Mon fichier de mise à jour indique v2.2.0. Est-ce le bon ?**
Oui. Certains outils affichent la mise à jour v1.2 d'Ultra Sun comme la version 2.2.0. C'est bien le
fichier qu'il vous faut.

**Il affiche "CIA is encrypted" (le CIA est chiffré) ou "Encrypted applications are not supported"
(les applications chiffrées ne sont pas prises en charge).**
Ce fichier est encore chiffré. Déchiffrez-le sur votre propre 3DS moddée avec GodMode9 : appuyez sur A
sur le fichier, puis "Decrypt file (SD output)" ; la copie va dans `/gm9/out`. Ou extrayez-le de
nouveau en suivant le guide d'extraction de 3ds.hacks.guide. Pourquoi : l'article
[game loading changes](https://azahar-emu.org/blog/game-loading-changes/) d'Azahar.

**Ai-je aussi besoin d'Azahar ou d'un autre émulateur ?**
Non. Stars Deluxe est une appli à part entière, avec l'émulateur intégré. Téléchargez la version pour
votre appareil uniquement depuis la page des releases du projet :

- Android : `StarsDeluxe-<version>.apk` (l'APK suffit)
- Mac : `StarsDeluxe-<version>-macos-arm64.zip`
- Windows : `StarsDeluxe-<version>-windows.zip`
- iPhone / iPad : `StarsDeluxe-0.1.0-beta.26-ios.ipa` (uniquement sur la beta.26 ; les releases
  suivantes arrivent via **Check for update** dans l'appli), ou `StarsDeluxe-<version>.starsmod`
  pour l'appli TestFlight

Le fichier `SHA256SUMS` de la page des releases est une liste de sommes de contrôle pour vérifier votre
téléchargement ; vous n'en avez pas besoin pour jouer.

## 2. Installer la mise à jour v1.2

**Comment installer la mise à jour v1.2 ?**
- **Android :** terminez la configuration initiale, puis sur l'écran d'accueil de l'appli, **Options
  (…) > Install CIA file** (Options (…) > Installer un fichier CIA), et choisissez votre mise à jour
  v1.2. Gardez environ 1 GB libre et attendez le message de réussite. Une fois la mise à jour
  installée, Stars Deluxe lance Ultra Sun tout seul.
- **Mac et Windows :** **File > Install Game Update...** (Fichier > Installer une mise à jour du
  jeu...) et choisissez le `.cia` de la mise à jour (ou faites glisser le `.cia` sur la fenêtre).
  Ajoutez ensuite votre jeu et lancez-le.

Voir [Installation sur Android](PLAYING.fr.md#installation-sur-android),
[macOS](PLAYING.fr.md#installation-sur-macos-puce-apple) et
[Windows](PLAYING.fr.md#installation-sur-windows-version-communautaire).

**Je ne trouve pas Install CIA file.**
Vous êtes sans doute encore dans la configuration initiale. Choisissez votre dossier **Applications**
(Applications), touchez **Next** (Suivant) et terminez la configuration ; l'option se trouve dans
**Options (…)** sur l'écran d'accueil de l'appli.

**J'ai touché installer et rien ne semble se passer.**
Sur Android, la progression de l'installation s'affiche dans une notification. Si vous n'en voyez
aucune, Stars Deluxe n'est pas autorisé à envoyer des notifications : activez-les dans Settings > Apps
> Stars Deluxe > Notifications (Paramètres > Applications > Stars Deluxe > Notifications) d'Android.
L'installation continue dans tous les cas, donc restez sur cet écran et attendez le message de
réussite. Si elle a été interrompue, réinstallez-la simplement.

**Est-ce que je peux simplement copier la mise à jour dans un dossier ?**
Non. Copier le `.cia` quelque part ne l'installe pas. Il doit passer par **Install CIA file**
(Android) ou **File > Install Game Update...** (Mac et Windows).

**Mon jeu est aussi un .cia. Qu'est-ce que j'en fais ?**
Un jeu en `.cia` doit lui aussi être installé : installez d'abord le jeu, de la même façon que la mise
à jour, puis installez la mise à jour v1.2. Le jeu demande beaucoup plus d'espace libre que la mise à
jour. Un jeu en `.3ds` ou `.cci` ne s'installe jamais : il va simplement dans votre dossier de jeux.

**Windows : j'ai installé la mise à jour mais Stars Deluxe ne la voit toujours pas.**
Vérifiez que vous l'avez installée dans Stars Deluxe, et pas dans un Azahar normal : les deux gardent
des dossiers de données séparés. Si vous avez créé un dossier `user` à côté de `Stars Deluxe.exe`
(installation portable), c'est là que Stars Deluxe garde ses données.

**Comment savoir si ça a marché ?**
Vous verrez l'écran titre de Stars Deluxe avec son ciel nocturne et sa propre musique. Si c'est le jeu
normal qui se lance à la place, la mise à jour n'est pas installée (voir la section 4).

## 3. Le jeu n'apparaît pas

**J'ai installé la mise à jour mais il n'y a aucun jeu dans la liste.**
La mise à jour v1.2 seule n'apparaît jamais comme un jeu. La liste affiche le fichier du jeu lui-même :

- Sur Android, mettez votre fichier de jeu (`.3ds`, `.cci` ou `.cxi`) directement dans le dossier que
  vous avez choisi comme **Applications**, pas dans un zip ni dans un sous-dossier. Touchez ensuite
  **Select Applications Folder** (Sélectionner le dossier des applications) et choisissez de nouveau ce
  dossier pour que la liste soit relue.
- Si votre jeu est un `.cia`, il doit d'abord être installé (voir la section 2).
- Le fichier doit être déchiffré : un jeu chiffré ne s'affiche pas et ne se lance pas.

**Android affiche "Can't use this folder" (Impossible d'utiliser ce dossier).**
Android ne laisse pas les applis utiliser la racine même de votre stockage. Ouvrez votre dossier (par
exemple `StarsDeluxe` pour le dossier utilisateur, ou le dossier qui contient votre jeu pour
**Applications**) et choisissez-le depuis l'intérieur.

**Quel dossier choisir comme dossier utilisateur ?**
Créez un nouveau dossier nommé `StarsDeluxe` à la racine de votre stockage et utilisez-le. N'utilisez
pas le dossier `3ds` d'Azahar, sinon les deux applis partageraient sauvegardes et paramètres.

**Mac / Windows : comment ajouter mon jeu ?**
Ajoutez-le à la liste des jeux. Sur Windows, double-cliquez sur la liste des jeux vide pour ajouter le
dossier qui contient votre jeu, ou ouvrez le fichier avec **File > Load File...** (Fichier > Charger un
fichier...). Un jeu en `.cia` s'installe à la place (voir la section 2) et apparaît ensuite dans la
liste.

**Il reste sur le logo au ciel nocturne ou sur "Starting..." (Démarrage...).**
Le jeu est en train de charger : laissez-lui une minute ou deux. Sur Windows, "Not Responding" (Ne
répond pas) peut aussi simplement vouloir dire qu'il est encore occupé à charger.

**Le jeu se lance mais reste sur un écran noir.**
Les causes les plus courantes, dans l'ordre :

1. La mise à jour v1.2 n'est pas installée, ou le fichier que vous avez installé n'était pas la mise à
   jour v1.2 d'Ultra Sun (voir la section 4).
2. Le jeu ou la mise à jour est encore chiffré (voir la section 1).
3. Windows : **New 3DS mode** (mode New 3DS) est désactivé (voir la section 9).
4. L'extraction est incomplète ou endommagée : extrayez-le de nouveau depuis votre propre 3DS.

Si ce n'est rien de tout cela, envoyez un journal (section 11).

## 4. "That wasn't the v1.2 update" (Ce n'était pas la mise à jour v1.2)

**Sur Android, j'ai installé un fichier et obtenu "That wasn't the v1.2 update". Qu'est-ce que ça veut
dire ?**
L'appli dit : "The file installed, but the Ultra Sun v1.2 update still isn't there, so Ultra Sun
would run as v1.0 and Stars Deluxe can't start." (Le fichier s'est installé, mais la mise à jour v1.2
d'Ultra Sun n'est toujours pas là, donc Ultra Sun tournerait en v1.0 et Stars Deluxe ne peut pas
démarrer.) Le fichier que vous avez installé était autre chose, le plus souvent le jeu lui-même. La
mise à jour est un `.cia` à part d'environ 67 MB, en général nommé avec "Update" et "v1.2". Un fichier
de plusieurs GB, c'est le jeu : mettez-le plutôt dans votre dossier de jeux, il n'a pas besoin d'être
installé. Installez ensuite la mise à jour avec **Install CIA file**, et Stars Deluxe démarre tout
seul.

**J'ai installé un fichier de 67 MB et j'ai toujours ce message.**
Vérifiez qu'il s'agit bien de la mise à jour d'**Ultra Sun**. La mise à jour d'Ultra Moon a la même
taille mais ne fonctionne pas avec Ultra Sun. Vous pouvez vérifier dans votre dossier utilisateur Stars
Deluxe, sous `sdmc/Nintendo 3DS/<zeros>/<zeros>/title/0004000e/` :

- un dossier nommé `001b5000` est la mise à jour d'Ultra Sun (la bonne) ;
- `001b5100` est la mise à jour d'Ultra Moon (ne fonctionne pas).

Dans `001b5000/content`, le fichier `.app` de la mise à jour v1.2 d'Ultra Sun fait exactement
70 115 328 octets.

**Et "The v1.2 update can't be read" (La mise à jour v1.2 ne peut pas être lue) ?**
La mise à jour s'est installée, mais son contenu est encore chiffré, ou n'est pas sous une forme que
l'émulateur peut ouvrir, donc le jeu tournerait en v1.0. Installez une copie fonctionnelle de la mise à
jour avec **Install CIA file** (elle remplace celle-ci). La meilleure est celle que vous extrayez de
votre propre 3DS.

**Le jeu affiche "Stars Deluxe is not active." (Stars Deluxe n'est pas actif.)**
Le message complet est "Stars Deluxe is not active. It needs the Pokemon Ultra Sun v1.2 update.
Install the update in the app, then start the game again." (Stars Deluxe n'est pas actif. Il a besoin
de la mise à jour v1.2 de Pokémon Ultra Sun. Installez la mise à jour dans l'appli, puis relancez le
jeu.) Le jeu normal continue de tourner en attendant. Installez votre mise à jour v1.2 (section 2),
même si la liste des jeux affiche déjà ver. 1.2, puis relancez le jeu.

**Mac / Windows : comment vérifier que la mise à jour est vraiment installée ?**
Lancez le jeu une fois, puis ouvrez `usum-onescreen.log` dans le dossier `sdmc` de votre dossier de
données Stars Deluxe (Windows : `%APPDATA%\Stars Deluxe\sdmc\`). Sa première ligne indique **v2080**
quand la mise à jour a fonctionné et **v0** quand ce n'est pas le cas. S'il indique toujours v0,
vérifiez le dossier et la taille de la mise à jour comme ci-dessus. S'ils semblent corrects, fermez
l'appli, supprimez le dossier `title\0004000e\001b5000` et installez une nouvelle copie de la mise à
jour extraite de votre propre 3DS.

## 5. Région : USA uniquement

**De quelle version du jeu ai-je besoin ?**
**Pokémon Ultra Sun (USA)** avec sa mise à jour v1.2. Les copies d'autres régions, comme la version
européenne, n'activent pas Stars Deluxe.

**Est-ce que ça marche avec Ultra Moon, Sun ou Moon ?**
Non. Seul Pokémon Ultra Sun fonctionne. Avec un autre jeu, l'appli le fait tourner comme un jeu normal,
avec la disposition d'origine sur deux écrans et sans menus HD. Si vous avez les deux jeux, extrayez
Ultra Sun.

**Est-ce que je peux utiliser un ROM hack d'Ultra Sun ?**
Non. Stars Deluxe est conçu pour Ultra Sun non modifié avec sa mise à jour v1.2 ; un hack casserait
probablement les menus ou n'activerait pas du tout Stars Deluxe.

**Est-ce que je peux jouer dans une autre langue ?**
Vous pouvez choisir la langue du jeu en commençant une nouvelle partie, et le texte propre au jeu
(noms, dialogues, descriptions) la suit. Les menus HD sont traduits en espagnol, français, allemand,
italien et portugais brésilien et suivent aussi la langue du jeu ; quelques-uns des textes les plus
récents s'affichent encore en anglais. Le jeu n'a pas de portugais : pour avoir les menus en
portugais, mettez `language = pt-BR` dans `usum-onescreen.ini`. Si vous jouez au jeu en japonais,
coréen ou chinois, les menus HD sont en anglais.

## 6. Commandes et manettes

**Comment utiliser le second écran de l'AYN Thor ?**
Stars Deluxe est fait pour se jouer sur un seul écran : tout ce qui se trouve sur l'écran inférieur de
la 3DS est redessiné sur l'écran principal, donc le petit écran du Thor n'est pas utilisé. Si vous avez
besoin de l'écran inférieur du jeu lui-même, appuyez sur **L + R** pour l'afficher sur l'écran
principal (il alterne entre désactivé, petit, grand).

**Mes boutons à l'écran ne s'affichent pas.**
Ils s'affichent d'eux-mêmes sur un téléphone sans manette. Avec une manette (une console portable comme
l'AYN Thor, ou une manette connectée), ils restent masqués. Pour les activer vous-même, appuyez sur
**Back** (Retour) (ou faites le geste retour depuis le bord de l'écran) pendant que vous jouez pour
ouvrir le menu latéral, puis **Overlay Options > Show Controller Overlay** (Options de superposition >
Afficher la superposition de la manette). Le même interrupteur les masque de nouveau.

**Un bouton est coupé au bord de l'écran, ou les boutons gênent.**
Dans le même menu latéral, **Overlay Options** permet de déplacer, redimensionner et estomper les
boutons à l'écran ; **Reset Overlay** (Réinitialiser la superposition) les remet à leur place de
départ. **On-screen controls over menus** (Commandes à l'écran par-dessus les menus), aussi dans les
options de superposition, détermine si les boutons restent au-dessus des menus HD (activé par défaut).

**Les boutons intégrés de ma console portable (AYN Thor, Retroid et autres) ne fonctionnent pas.**
Configurez-les dans **Settings > Gamepad** (Paramètres > Manette) (appuyez sur chaque bouton quand
c'est demandé). Vérifiez aussi que votre dossier utilisateur Stars Deluxe est bien son propre dossier
`StarsDeluxe`, et pas le dossier `3ds` d'Azahar : si les deux applis partagent un dossier, elles
partagent les paramètres, commandes comprises.

**Est-ce que je peux utiliser une manette sur Mac ou Windows ?**
Oui, les manettes Xbox et d'autres fonctionnent. Configurez la vôtre dans **Controls > Input**
(Commandes > Entrée) des paramètres : sur Windows **Emulation > Configure...** (Émulation >
Configurer...), sur Mac **Stars Deluxe > Settings...** (Stars Deluxe > Paramètres...) (Cmd+,).
Vous pouvez aussi jouer au clavier.

**Que fait chaque bouton ?**
Le tableau complet se trouve dans [Commandes](PLAYING.fr.md#commandes). Ceux sur lesquels les joueurs
posent le plus de questions :

- **X** : le menu. **R + Y** en exploration : sauvegarde rapide.
- **L + R** (clavier Mac : **F9**) : afficher l'écran inférieur du jeu lui-même.
- **ZL** : toucher l'écran inférieur à l'endroit du curseur ; le stick C le déplace.
- Pokémon Refresh : maintenez **ZL** et bougez le stick C pour caresser ou brosser ; **Y** ouvre le
  plateau de Poké Beans ; **B** permet de quitter.

**Est-ce que je peux toucher l'écran de mon téléphone ?**
Sur de nombreux écrans HD, oui : les commandes de combat, les capacités, le Sac, le menu X, l'Équipe et
d'autres. La liste complète se trouve dans [Limites connues](PLAYING.fr.md#limites-connues). Ailleurs,
utilisez les boutons à l'écran. Le jeu se joue uniquement en mode paysage.

## 7. Performances : résolution, Vulkan ou OpenGL, profils

**À quelle vitesse est-ce censé tourner ?**
L'exploration tourne à 60 fps ; les combats et les menus tournent aux 30 fps d'origine du jeu, comme
dans le jeu original. L'exploration à 60 fps demande environ deux fois la puissance de l'original, ce
qui explique qu'un téléphone milieu de gamme puisse sembler lent.

**Ça rame. Qu'est-ce qui aide le plus ?**
Essayez ceci dans l'ordre, puis relancez le jeu :

1. Baissez la résolution : **Settings > Graphics > Internal Resolution** (Paramètres > Graphismes >
   Résolution interne) à 1x ou 2x (Mac et Windows : **Graphics > Enhancements** dans les paramètres).
2. Désactivez le filtre de textures (Anime4K aussi).
3. Mettez `fps60 = off` dans `usum-onescreen.ini` pour avoir les 30 fps d'origine du jeu partout. Le
   fichier se trouve dans le dossier `sdmc` de votre dossier utilisateur Stars Deluxe (Android :
   `StarsDeluxe/sdmc/usum-onescreen.ini` ; Windows : `%APPDATA%\Stars Deluxe\sdmc\`). Avec
   `fps60 = off`, l'horloge CPU émulée peut descendre à 100%.

L'exploration à 60 fps (`fps60 = field`) demande que l'horloge CPU émulée soit à 200% et la résolution
à 4x ou moins. Voir [Paramètres](PLAYING.fr.md#paramètres-usum-onescreenini) et
[Performances](PLAYING.fr.md#performances-ayn-thor-résolution-4x).

**Vulkan ou OpenGL ?**
Utilisez celui qui tourne le mieux sur votre appareil.

- **Android :** **Settings > Graphics > Graphics API** (Paramètres > Graphismes > API graphique).
  Vulkan convient en général aux téléphones et consoles portables Snapdragon (Adreno). Sur les
  téléphones Mali (de nombreuses puces MediaTek), essayez les deux et gardez le plus rapide. Si
  l'appli se ferme **pendant que le jeu tourne** sous Vulkan, elle passe d'elle-même à OpenGL ES et
  vous le signale (Android 11 et plus récent) ; si vous la fermez vous-même tôt, ce n'est plus le
  cas. Vous pouvez revenir en arrière dans le même réglage.
- **Windows :** **Emulation > Configure... > Graphics** (Émulation > Configurer... > Graphismes).
  Vulkan est en général le plus rapide. Sur les puces graphiques plus anciennes, c'est parfois OpenGL
  qui fonctionne ; si un démarrage sous Vulkan ferme l'appli, le démarrage suivant utilise OpenGL et
  vous le signale.

**Pourquoi l'appli a-t-elle choisi des réglages bas sur mon téléphone ?**
Stars Deluxe choisit ses réglages graphiques de départ selon l'appareil. Les téléphones dont le GPU est
d'une catégorie inférieure à celui de l'AYN Thor (anciens Adreno, anciens Mali, PowerVR) démarrent en
2x (1x sur les plus faibles) sans filtre de textures, certains sous OpenGL ES, et les téléphones les
moins puissants démarrent avec l'exploration aux 30 fps d'origine du jeu. Une valeur que vous avez
réglée vous-même est conservée. Voir [Recommended specs](../PLAYING.md#recommended-specs) (guide en
anglais).

**Le monde en 3D est pixelisé, pas en HD.**
La partie HD, ce sont les menus et les écrans de combat. Le monde en 3D suit la résolution de
l'émulateur : augmentez **Internal Resolution** (essayez 2x ou 3x) et activez un filtre de textures si
votre appareil suit.

**Les visages et les vêtements ont des taches noires ou des blocs.**
Activez **Settings > Graphics > Accurate Multiplication** (Paramètres > Graphismes > Multiplication
précise ; Mac et Windows : **Graphics > Advanced > Accurate multiplication** dans les paramètres) et
relancez le jeu. Cela peut rendre le jeu un peu plus lent sur certains téléphones.

**Ça saccade la première fois que je vais dans un nouvel endroit.**
L'émulateur construit les shaders la première fois qu'il rencontre un effet. Ça devient plus fluide à
mesure que vous jouez, et les mêmes lieux et combats sont plus rapides la deuxième fois. Le premier
combat sauvage après le lancement de l'appli peut aussi saccader brièvement.

**La musique est lente.**
Cela veut dire que le jeu tourne un peu en dessous de la pleine vitesse : l'émulateur ralentit le son
plutôt que de le laisser grésiller. Baissez la résolution ou mettez `fps60 = off`.

**Il y a un flou doux ou un voile en exploration.**
C'est le flou de profondeur de champ du jeu lui-même, pas un bug ; il se voit simplement davantage aux
résolutions élevées. Si vous voyez une bordure fantôme le long des bords de l'écran, `edge_blur = off`
dans `usum-onescreen.ini` supprime le flou des bords du jeu (expérimental).

## 8. Sauvegardes : les transférer d'un appareil à l'autre

**Où est ma sauvegarde ?**
C'est un seul fichier nommé `main`, dans le dossier de l'appli, sous
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/00040000/001b5000/data/00000001/`. Pour ouvrir le dossier :

- **Android :** appuyez longuement sur le jeu et choisissez **Open Save Data Folder** (Ouvrir le
  dossier des données de sauvegarde).
- **Mac et Windows :** dans la liste des jeux, faites un clic droit sur Ultra Sun et choisissez
  **Open > Save Data Location** (Ouvrir > Emplacement des données de sauvegarde).

**Comment transférer ma sauvegarde sur un autre appareil ?**
1. Sur le nouvel appareil, lancez le jeu une fois et sauvegardez, pour que le dossier de sauvegarde
   existe.
2. Fermez Stars Deluxe sur les deux appareils.
3. Faites une copie du `main` qui se trouve déjà sur le nouvel appareil, puis copiez votre `main`
   par-dessus.
4. Lancez le jeu et choisissez Continue (Continuer).

Les sauvegardes passent d'une version à l'autre entre Android et Mac, et le dossier de sauvegarde est
le même sur Windows. Toutes les étapes :
[Importer votre propre sauvegarde](PLAYING.fr.md#importer-votre-propre-sauvegarde).

**Est-ce que je peux poursuivre ma sauvegarde 3DS ?**
Oui, avec une copie de sauvegarde de votre propre partie d'Ultra Sun, faite avec un gestionnaire de
sauvegardes comme Checkpoint ou JKSM. C'est le même fichier unique `main` (445 440 octets), rien à
convertir. Ce doit être une sauvegarde d'Ultra Sun : Ultra Moon est un jeu différent.

**Est-ce que je peux ramener ma sauvegarde sur ma 3DS ?**
La sauvegarde reste une sauvegarde normale d'Ultra Sun : Stars Deluxe change ce que vous voyez, jamais
le fichier de sauvegarde. Copiez `main` depuis ce même dossier et restaurez-le avec votre gestionnaire
de sauvegardes. La restauration sur une vraie 3DS n'a pas été testée, donc gardez votre copie de
sauvegarde 3DS d'origine jusqu'à ce que vous ayez vérifié la partie sur la console.

**Les sauvegardes d'état se transfèrent-elles aussi ?**
Transférez votre sauvegarde en jeu (`main`), pas les sauvegardes d'état (save states). Une sauvegarde
d'état est liée à la build de Stars Deluxe qui l'a créée, donc une build plus récente risque de ne pas
la charger.

**Mettre à jour Stars Deluxe va-t-il supprimer ma sauvegarde ?**
Non. Vos sauvegardes se trouvent dans votre dossier utilisateur, pas dans l'appli : installez le nouvel
APK par-dessus l'ancien (ne désinstallez pas d'abord), remplacez l'appli Mac, ou décompressez la
nouvelle version Windows par-dessus l'ancien dossier. Faites quand même une copie de `main` avant
chaque mise à jour.

**Est-ce que je peux utiliser la sauvegarde de quelqu'un d'autre ?**
Non. Ne téléchargez et ne partagez jamais les sauvegardes d'autres personnes.

## 9. Mac, Windows et iPhone / iPad

**Quels Mac sont compatibles ?**
Un Mac à puce Apple (M1 ou plus récent) avec macOS 13.4 (Ventura) ou ultérieur. Les Mac Intel ne sont
pas pris en charge.

**Mac : l'appli ne s'ouvre pas.**
L'appli n'est pas signée par un compte développeur Apple, donc le premier lancement est bloqué :
ouvrez System Settings > Privacy & Security (Réglages Système > Confidentialité et sécurité) et cliquez
sur "Open Anyway" (Ouvrir quand même) sous le message concernant Stars Deluxe (il apparaît après une
première tentative d'ouverture de l'appli). macOS le redemande une fois après que vous avez remplacé
l'appli par une nouvelle version. Si macOS indique que l'appli "is damaged" (est endommagée), exécutez
`xattr -dr com.apple.quarantine "/Applications/Stars Deluxe.app"` dans Terminal. Si elle se ferme
encore toute seule, voir [Installation sur macOS](PLAYING.fr.md#installation-sur-macos-puce-apple)
pour le rapport de plantage et le journal à joindre.

**Y a-t-il une version Windows ?**
Oui : une version communautaire par HXW (Waysel07 sur GitHub). Elle nécessite Windows 10 ou 11 64 bits
et un GPU compatible Vulkan ou OpenGL 4.3. C'est une appli à part entière (Azahar avec le mod intégré),
donc ne mettez pas le zip ni ses fichiers dans le dossier `mods` ou `load` d'Azahar. Décompressez-la où
vous voulez (par exemple `C:\Games`) et lancez `Stars Deluxe.exe`. Elle a été moins testée que les
versions Android et Mac. Étapes :
[Installation sur Windows](PLAYING.fr.md#installation-sur-windows-version-communautaire).

**Windows affiche "Windows protected your PC" (Windows a protégé votre ordinateur), ou mon antivirus
la bloque.**
La build n'est pas signée. Pour SmartScreen, cliquez sur **More info > Run anyway** (Informations
complémentaires > Exécuter quand même) (à faire une seule fois). Pour un avertissement de l'antivirus,
vérifiez votre téléchargement avec le `SHA256SUMS` de la page des releases et ajoutez une exception
pour le dossier de Stars Deluxe.

**Windows : le jeu se ferme ou revient au jeu normal au bout de quelques secondes.**
Activez **New 3DS mode** : **Emulation > Configure... > System** (Émulation > Configurer... > Système)
(Stars Deluxe vous le demande aussi s'il est désactivé). Ultra Sun peut aussi avoir son propre
réglage : clic droit dessus dans la liste des jeux > **Properties** (Propriétés) > **System**. Stars
Deluxe a besoin de la mémoire supplémentaire de la New 3DS.

**Windows : comment jouer en plein écran ?**
Appuyez sur **F11** ; F11 ou Échap permet d'en sortir.

**Windows : où sont mes fichiers ?**
Dans `%APPDATA%\Stars Deluxe` (collez ça dans la barre d'adresse de l'Explorateur de fichiers),
séparément de tout Azahar que vous auriez déjà. Un dossier `user` à côté de `Stars Deluxe.exe`, créé
avant le premier lancement, garde tout à côté de l'exe à la place.

**Est-ce que ça tourne sous Linux ou sur Steam Deck ?**
Pas officiellement. Des joueurs ont signalé que la version Windows fonctionne via Proton, et l'appli
Android dans Waydroid avec **Graphics API: OpenGL ES** (API graphique : OpenGL ES), plus lentement que
sur un téléphone. Voir
[Non pris en charge mais signalé comme fonctionnel](PLAYING.fr.md#non-pris-en-charge-mais-signalé-comme-fonctionnel).

**Est-ce que je peux jouer sur iPhone ou iPad ?**
Oui, avec l'appli communautaire de goldn3. Elle nécessite iOS 16 ou plus récent. Il y a deux façons
de l'installer :

- **TestFlight, sans ordinateur :** installez l'appli Stars Emulator via TestFlight, puis importez-y le
  `StarsDeluxe-<version>.starsmod` de la release.
- **Sideload :** installez `StarsDeluxe-0.1.0-beta.26-ios.ipa` (l'appli Stars Deluxe) depuis la page
  de la release beta.26 avec votre propre outil de sideload. Le mod est intégré, et les releases
  suivantes arrivent via **Check for update** (Rechercher une mise à jour) dans l'appli.

Le lien TestFlight et le guide complet, étape par étape, sont dans #ios-installation-guide sur le Discord.

**Comment transférer ma sauvegarde sur iPhone ou iPad ?**
Lancez le jeu une fois, puis quittez-le. Appuyez longuement sur le jeu et choisissez **Import Save**,
ou **Import from Browser** pour envoyer la sauvegarde depuis un ordinateur connecté au même Wi-Fi.

**La version iPhone / iPad a-t-elle besoin du JIT ?**
Elle tourne bien mieux avec le JIT activé. Sur iOS 27, l'appli peut l'activer elle-même : associez-la
une fois avec le code qu'elle affiche, et activez LocalDevVPN ; la première fois, elle télécharge
l'image disque développeur d'Apple (environ 20 MB). Sur les iOS plus anciens, utilisez StikDebug.

## 10. Mystery Gift (Cadeau Mystère) : les serveurs sont hors ligne

**Est-ce que je peux utiliser Mystery Gift ?**
Pas par Internet : Nintendo a fermé les serveurs en ligne de la 3DS en avril 2024, donc Mystery Gift
par Internet ne peut pas se connecter et il n'y a rien à récupérer. Stars Deluxe n'a pas non plus de
jeu en ligne (Combat et Échange de la Festi Plaza, Quick Link) : voir
[Limites connues](PLAYING.fr.md#limites-connues).

**Pouvez-vous partager des Pokémon d'événement ou des cadeaux ?**
Non. Stars Deluxe n'inclut et ne partage aucun fichier de jeu, cadeaux compris.

**Est-ce que je peux utiliser le QR Scanner ?**
Pas sur Android : l'appli ne prend pas en charge la caméra. Sur Mac et Windows, ça devrait marcher,
mais ce n'est pas testé : enregistrez le QR code sous forme d'image, puis dans **System > Camera**
(Système > Caméra) des paramètres, réglez **Camera Image Source** (Source d'image de la caméra) sur
**Still Image** (Image fixe) et choisissez le fichier. Le bouton QR Scanner reste dans le menu X.

## 11. Comment envoyer un journal

**Où signaler un bug ?**
Sur la page GitHub Issues de ce projet (le formulaire "Bug report" (Rapport de bug)), ou dans
#bug-reports sur le Discord (pour Windows, mettez "Windows" dans le titre). Pas à Azahar : ses
développeurs ne prennent pas en charge cette build modifiée. Indiquez l'appareil, la version de
l'appli, ce que vous avez fait et ce que vous avez vu ; une capture d'écran ou un court clip aide.

**Android : comment récupérer les journaux ?**
Pendant que le jeu tourne, appuyez sur **Back** (ou balayez depuis le bord de l'écran) pour ouvrir le
menu en jeu et choisissez **Export logs** (Exporter les journaux). Cela enregistre un seul zip,
`report-<date>-<time>.zip`, dans le dossier `reports` à l'intérieur de votre dossier utilisateur Stars
Deluxe (ouvrez-le avec l'appli Fichiers du téléphone). Il contient les journaux et les paramètres, pas
de sauvegardes. Postez ce zip.

**Android : l'appli se ferme avant que je puisse atteindre ce menu.**
Envoyez les fichiers eux-mêmes depuis votre dossier utilisateur Stars Deluxe : `log/azahar_log.txt`,
`log/azahar_log.old.txt` et `sdmc/usum-onescreen.log`. Chaque lancement déplace le journal de la
session précédente vers `.old`, donc récupérez-les juste après le plantage. Si l'appli s'est fermée au
démarrage, c'est `log/azahar_log.crash.txt` qui contient le plantage.

**Mac : quels fichiers ?**
`usum-onescreen.log` et `usum-onescreen.ini` depuis
`~/Library/Application Support/Stars Deluxe/sdmc/`, et `azahar_log.txt` depuis son dossier `log/`. Si
l'appli se ferme toute seule, ajoutez aussi l'entrée "azahar" la plus récente des Crash Reports
(Rapports de plantage) de l'app Console.

**Windows : quels fichiers ?**
`%APPDATA%\Stars Deluxe\log\azahar_log.txt` et `%APPDATA%\Stars Deluxe\sdmc\usum-onescreen.log`
(dans le dossier `sdmc`, pas à côté du `.3gx`). Collez `%APPDATA%\Stars Deluxe` dans la barre
d'adresse de l'Explorateur de fichiers pour y accéder.

**J'ai relancé le jeu depuis que le bug s'est produit.**
Les journaux sont réécrits à chaque lancement, donc copiez-les avant de relancer quand vous le pouvez.
`usum-onescreen.prev.log`, à côté de `usum-onescreen.log`, est le journal de la session d'avant.

**Qu'est-ce que je ne dois jamais joindre ?**
Des fichiers de jeu, des sauvegardes provenant du jeu de quelqu'un d'autre ou des clés.
