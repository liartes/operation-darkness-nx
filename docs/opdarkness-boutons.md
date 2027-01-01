# Images et noms des boutons dans le style de la Switch

Demande de l'utilisateur (2027-01-01), sur le modèle de ds2-nx (docs/button-icons.md de ce projet). Le jeu montre les boutons de la manette Xbox 360 ;
sur la Switch, le portage les redessine au démarrage à partir des images du joueur. Rien du jeu n'est livré.

## Où sont les images

À deux endroits seulement (les 2 493 images compressées du jeu et les 299 de l'interface XUI ont été passées en revue) : une planche, et
les pages du tutoriel.

La planche : `2D/ICON/m08_ico1000a.cel`, une table de 13 cases puis une DDS DXT5 de 128x128 et ses 8 niveaux. Le nom est dans l'exécutable
(0x82106C14). Les `2D/MENU/m08_ico*.ptc` du disque sont des images factices barrées du mot « dummy » en japonais ; rien dans l'exécutable ne les nomme.

| Case | Xbox 360 | Switch |
|---|---|---|
| M08_ICO0020, 0030, 0040, 0050 | A, B, X, Y (billes de couleur) | A, B, X, Y, billes gris foncé |
| M08_ICO0030B, 0020B | petits B et A des fenêtres | les mêmes, gris foncé |
| M08_ICO0060, 0070 | START, BACK | +, − |
| M08_ICO0080 | LB, RB | L, R |
| M08_ICO0090 | LT, RT | ZL, ZR |
| M08_ICO0000, 0010A, 0010B | croix | inchangée |

Les boutons agissent par lettre (`input_xbox_layout = false`, notre défaut) : A reste A. Avec `true`, chaque place montre la lettre de la Switch (B à la place de A...).

## Comment

- `app/src/opdarkness/od_boutons_dessin.cpp` : sans dépendance au moteur. L'ancienne marque est effacée en remplissant sa boîte d'après son bord, ce qui garde le
  dégradé du bouton ; la bille est grisée ; la lettre est écrite avec la police du jeu (`XUI/xarialuni.ttf`). Compression DXT5, lettrage et gris repris de ds2-nx.
  Une planche dont l'empreinte n'est pas celle du disque est laissée telle quelle.
- `app/src/opdarkness/od_boutons.cpp` : avant que les fichiers du jeu soient montés. Résultat dans `cache/buttons_v<version>_<letter|position>_<empreinte>.cel`, et
  `SetHostFileOverride` (port 693 de la base) le sert à la place du fichier du jeu. Environ 0,9 s la première fois (émulateur), puis relu. Changer
  `kVersionDessin` quand le dessin change.
- Réglage `od_button_icons` : `auto` (Switch : Nintendo, PC : Xbox), `nintendo`, `xbox`.
- Voir le dessin hors du jeu : `tools/tests/od_boutons_essai.cpp` (commande en tête du fichier).

## Les pages du tutoriel

- `event/tutorial_*e.cel` (anglais) et `tutorial_*.cel` (japonais) : des images de 1280x720 où le bouton est dessiné dans le texte. Toujours la même bille que celle de
  la planche, A ou X : 29 boutons sur 23 pages, dont 11 sur les 8 pages anglaises.
- Leur codec (« PTC+MSHM ») ne se trouve que dans le jeu. `app/src/opdarkness/od_boutons_pages.cpp` laisse donc le jeu décoder la page (sub_823A0400), puis recolle la bille
  redessinée, avant que le rendu lise la texture. La page est reconnue à l'empreinte de ses 4096 premiers octets ; la table (empreinte, place, bouton) est dans
  `od_boutons_dessin.cpp`, positions vérifiées en superposant la bille d'origine.
- Contrôle du 2027-01-01 : avec les boutons de la Switch, ces 23 pages changent et les 2 470 autres images sont identiques octet pour octet (version PC).
- Essais, sur PC : `--od_ptc_extraire=<dossier>` fait décoder par le jeu toutes ses images PTC et les écrit en PPM (données du jeu : jamais versionnées).
- sub_823A0400 est appelée directement : après un changement d'accroche, `tools/linux/codegen.sh`.

## L'écran titre et les phrases (2027-01-01, demande de l'utilisateur)

- **« Press START button » -> « Press + button »** : cinq images DXT5 de 384x128 superposées (texte, halo rouge, trois flammes) dans `XUI/sop_0002_000.xzp`, le seul fichier que le
  jeu lit pour cet écran (les mêmes sont dans `opdark_visual.xzp`, jamais ouvert). Format « XUIZ » : table {taille, place, nom UTF-16}, pixels en mots de 16 bits inversés.
  « Press » et « button » se rapprochent de 40 pixels (blocs déplacés tels quels) ; le + a la couleur, l'épaisseur et le halo de la jambe du T de START ; les flammes de START
  ne sont gardées qu'autour de lui. `EcranTitre`, od_boutons_dessin.cpp ; l'empreinte de chaque image est vérifiée, sinon le fichier reste tel quel.
- **Phrases** de `TEXT/List_2.bin` (table de 523 adresses petit-boutistes, puis du Shift-JIS) : « Press START » et « Press BACK » deviennent « Press ＋ » et « Press － » (les signes larges du
  Shift-JIS, bien lisibles), complétées par des zéros : ni la taille ni les adresses ne changent. **Trois phrases**, pas 45 comme écrit d'abord ici : jeter une arme, jeter un objet
  (Inventory ; vues à l'écran) et « to return to the game » (jamais vue : aucun écran trouvé). `Phrases`, même fichier.
- Les trois résultats (planche, titre, phrases) sont gardés dans `cache/` (nom = version + empreinte du fichier du jeu, `.ok` = empreinte du contenu) ; un fichier abîmé est refait.
- **Rien à changer** : « Press A / B / X / Y » (par lettre) ; « trigger » dans le tutoriel (le déclencheur d'une action, pas la gâchette) ; « D-pad ».
- **Laissés** : le glossaire de la Xbox (phrases 24 à 60 : « left bumper », « Xbox Guide button »...), dont aucun affichage n'a été trouvé ; « Press the Xbox Guide button... » (463), qui ne
  sort que sans profil de joueur ; « Xbox LIVE » ; les textes japonais (List_1.bin).

## Défaut de la base trouvé : la liste des fichiers jamais réutilisée

`SetHostFileOverride` (port 693) et la liste des fichiers gardée (port 264) se gênaient : la liste notait le nom du fichier de remplacement, ne correspondait donc jamais à la carte, et chaque
démarrage relisait les 5 435 fichiers. Lite : **9,4 s au lieu de 0,45** (nro-e15). Corrigé dans le SDK (`HostPathEntry::disk_name()`) : 0,57 s au deuxième démarrage de nro-e16, le premier refait la liste. À
signaler à la base (étape 10 du plan) ; ds2-nx se sert de la même fonction : à y regarder.
