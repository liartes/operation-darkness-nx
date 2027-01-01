# Operation Darkness sur la base « ultimate » : inventaire et plan

Établi le 2026-12-30, avant toute modification de code (étape 1 de `rebasing-a-port-prompt.md`). **Validé par l'utilisateur le 2026-12-30.**

- Base : renut_nx_ultimate_base, commit **4ed568fb** (2026-12-29, ports jusqu'au n° 2099) ; **76053388** (ports 1993 et 2100 à 2218)
  repris dès le 2026-12-30. Le premier commit de la branche
  `ultimate` a exactement le même arbre (vérifié).
- Portage de départ : branche `renut`, commit 2bc498e = version **1.0.0** publiée. Elle ne change pas et reste jouable.
- Jeu : titre 415407D2, XDK **2.0.6534** (Direct3D 9, XACT, XAUDIO, XUI).

## 1. Ce qui a été vérifié

| Question | Résultat |
|---|---|
| Lignée | Notre moteur de rendu vient de sa2-nx 1.0.3.1 (adf3a4e), lui-même issu de banjo-nx, comme la base. La base ne cite pas ce portage : rien de notre travail n'y est entré directement. |
| Fonctions Direct3D du jeu | La table de la base pour le XDK 6534 (326 fonctions) en retrouve **318** dans notre image, sans ambiguïté ; 4 ont deux candidats (à lire à la main : SetGammaRamp, SetPWLGamma, LineTexture_LockRect, BeginRingManual) ; 4 absentes (GetFunction x2, StateBlock x2). |
| Différence de méthode | Aujourd'hui nous n'interceptons qu'une trentaine de fonctions et relisons l'état dans la structure du device. La base intercepte toutes les fonctions d'état. On prend la forme de la base. |
| Traducteur de shaders | Compilé sous Linux sans modification ; nos **176** shaders passent jusqu'au SPIR-V et au GLSL, 0 erreur. |
| glslang (traduction par la console) | **174 / 176** acceptés. Les 2 refus (cubes) viennent d'une macro, `0##u` : une ligne à ajouter à la préparation. Témoin : l'ancien HLSL, 176 / 176. Pas encore essayé au-delà de l'analyse (légalisation, uam). |
| Passes GLSL | La base en a 81 ; 41 changent nos shaders ; nous en avons 6 en C++ ; ds2-nx en a déjà porté 9 autres ; **26 restent à écrire**. |
| Natifs déjà écrits par les autres portages | **387** fonctions reconnues à coup sûr dans notre jeu (dont 142 grosses fonctions XAudio2 et 38 de la bibliothèque C) ; 41 sont dans notre liste de fonctions chaudes. |
| Scripts | Ceux de la base sont pour Windows (une trentaine de `.ps1` et `.bat`). La compilation Linux est prévue dans ses CMake ; ds2-nx a déjà des équivalents (`tools/linux`). |

Ces essais portent sur les outils et le texte des shaders. Rien n'a encore été compilé ni affiché avec le jeu.

## 2. Liste A : propre au jeu, à greffer (un commit par pièce)

| Pièce | Notre source | Remarque |
|---|---|---|
| Manifeste, fonctions, tables de saut | opdarkness_manifest.toml, opdarkness_overrides.toml | setjmp 0x826A6360 / longjmp 0x826A5E10 : **ne pas** les déclarer (vidéo d'introduction brouillée sinon) |
| Options du générateur | codegen_flavor.toml | Registres vectoriels v14-v31 et v64-v127 gardés dans le contexte (décodeur vidéo hors convention) : par `non_volatile_as_local_keep` de la base, plus large que Katamari ; 759 retours des Sleep + 2 à garder avec `elide_lr_stores` |
| Adresses Direct3D et structure du device 6534 | d3d_native.h, hooks | Table de la base + notes 6534 de xdk-notes.md |
| Attentes Sleep(0) par site d'appel | od_sommeil.cpp | Sans cela le jeu tourne à ~8 images/s. Comparer avec `spin_waits.txt` (port 1188) |
| Rendez-vous des fils audio | od_audio.cpp | -12 points de charge mesurés sur la console |
| Compresseur audio, log10 | od_compresseur.cpp, od_copies.cpp | |
| Comptes de références, produit de matrices, chronomètre coupé | od_comptes, od_matrices, od_chrono | Repassent au garde-fou de la base (natif gardé si ≤ 80 % des cycles) |
| memcpy / memset / memmove | od_crt.cpp | Remplacés par ceux de la base si elle les reconnaît |
| Lecture des fichiers : parade du tampon nul | od_lecture.cpp | Écran noir au démarrage |
| Second fil (mise à jour des scènes) | od_fil_maj.cpp | Gardé : -0,50 ± 0,17 ms par image sur la console |
| Accélération des chargements | od_boost_chargement.cpp | La base n'accélère que la compilation des shaders |
| Flou de profondeur allégé, ombres découpées | od_retouches.cpp | Déjà validés par l'utilisateur ; à réécrire sur le nouveau texte HLSL |
| Régulateur de définition (720 / 540 / 480 / 360, descente 21 ms, remontée 18 ms) | defauts.toml, surfaces.cpp | D'abord essayer les clés de la base (`banjo_renut_dynamic_*`) ; greffer seulement ce qui manque |
| Test alpha « égal à 1 » (bâtiments de la mission 2) | od_renut_test_alpha_tolerant | La base a `RENUT_ALPHA_TEST_UNORM8` (port 209, éteint), écrit pour le même défaut : candidat à la place du nôtre |
| Icône, noms, dossier du joueur | | Voir section 6 |

## 3. Liste B : la base l'a déjà, le nôtre est laissé

| Notre travail | Forme de la base |
|---|---|
| Verrou des manettes ; allocateur AllocRange ; propriétaire des sections critiques lu dans le PCR | ports 46 ; 56 et 474 ; 93 |
| Fenêtre du jeu alignée sur 2 Mo ; code du .nro en blocs | guest_memory_switch ; ports 373 et 387 |
| File du rendu sans verrou ; comparaison du device par masques et préchargement | port 105 ; delta de la base |
| fmadds arrondis une fois | port 96 |
| Quatre cœurs, cache des trames XMA | `banjo_system_core`, `banjo_xma_frame_cache` |
| Copies localisées en masse, PGO, LTO | localize_native.py, post_codegen.py, banjo_pgo.cpp, pgo-inplace |
| Clavier de la Switch | port 830 |
| Redémarrage des bandes (0xFFFF) dans deko3d | `wantedRestart` de plume (triangles étirés : à revoir en images) |
| En-têtes de surface dans l'ordre des commandes (brume qui clignotait) | `banjo_renut_all_surface_headers`, **laissée éteinte** : elle fermerait le dessin rapide (partie 7) ; contrôle de la brume à l'étape 4 |
| Table des shaders installés à l'exécution | `InstalledShaderTable` (paquet à côté du .nro) : remplace nos fiches séparées |
| Manette par script | `input_script` |
| Horloge du jeu sans verrou | `clock_lock_free` (`clock_no_scaling` n'est plus nécessaire a priori) |

## 4. Liste C : la base ne l'a pas

| Pièce | Décision proposée |
|---|---|
| **Traduction des shaders par la console** (chaîne C++, écran d'installation, shaders compilés pendant la partie) | Greffée (choix de l'utilisateur). La base ne fait les shaders que sur PC ou dans un navigateur |
| Attente à délai nul qui rend « pas prêt » quand le verrou interne est pris | La voie rapide des événements est réglée (port 1671), les autres voies ont encore le défaut : correction de 2 ms greffée, à signaler à la base |
| glslang : lecture du HLSL et verrou | Greffés (nécessaires à la chaîne) |
| Captures programmées, enregistrement / rejeu, pause à une image exacte | Greffés comme outils d'essai (servent à prouver que l'image est identique) |
| Scripts Linux | Repris de ds2-nx et adaptés |

## 5. Laissé derrière

- L'ancien rendu natif Vulkan de la Switch et du PC (src/me, src/cpu, traducteur, variantes) : reste sur `renut`.
- Nos diagnostics terminés : mesure du TLB, relais des couleurs, od_renut_diag_*, journal setjmp, relevé mémoire.
- Le code Katamari de la base (sauf katamari_keys.cpp, qui est du code commun : gardé) : ses listes (appels indirects, fonctions chaudes, préchargements,
  écritures silencieuses), ses natifs propres, ses profils PGO, ses tomls, son dossier, sa liste de contenus.
- Compression des vidéos et du son (étape 8 du guide) : pas faite.

La version PC ne sert plus qu'aux essais (même rendu que la Switch, par Vulkan).

## 6. Pour le joueur

- Même dossier `switch/operation-darkness-nx`, même `operation-darkness-nx.nro`, même `opdarkness.toml`, sauvegarde lue au
  même endroit (à vérifier au premier essai dans l'émulateur, avec une copie).
- Les shaders seront refaits une fois au premier lancement (~6 min 20 mesurées avec la 1.0.0 ; la nouvelle durée est
  inconnue : plus de passes, mais des shaders plus courts).
- Anciennes clés du toml : table à écrire dans `docs/opdarkness-ultimate-notes.md` ; une clé inconnue doit être ignorée
  avec une ligne au journal, jamais bloquer le jeu.

## 7. Réglages choisis d'avance

- (**Remplacé le 2026-12-31 : fil de rendu allumé, notes de l'étape 8.**) **Pas de fil de rendu** (`renut_direct = true`, la forme de la base) : **décision de l'utilisateur du 2026-12-30** (la dernière du
  jour, après être passé par « fil gardé »), sur l'avis du développeur de la base : ses nouveautés (ports 2100 à 2218) retirent
  beaucoup de travail au fil de dessin dans ce mode. Mesuré sur la 1.0.0 (console, 2026-11-13, 20 intervalles de combat les plus
  chargés, 49 images/s) : fil de dessin 69 % d'un cœur (14,0 ms par image), fil de rendu 55 % (11,1 ms), processeur 218 % sur 400.
  La base n'a encore mesuré aucun jeu comme le nôtre (peu de dessins **et** fil de dessin très occupé : « not tried »), et le jeu
  doit tenir 60 images/s pour que le son et l'image restent ensemble : à l'étape 8, même mission avec true puis false (deux
  lancements, tools/render_thread_ab.py fait le tableau), garder ce qui tient le mieux 60.
- **À faire avec ce mode** : une de nos accroches qui attendrait le fil de rendu s'attendrait elle-même (Sonic Transformed : 13,7
  images/s au lieu de 51) : demander render_thread::DirectOn() dans chaque greffe de l'étape 4. Contrôle : une partie avec
  `renut_direct_verify = true`, 0 différence.
- **Pour le reste, coller aux propositions de la base** (demande de l'utilisateur du même jour) : un écart demande une preuve sur
  notre jeu. Le relais des couleurs, coupé dans la 1.0.0 pour ses défauts aux fondus, reprend la valeur de la base (allumé,
  corrigé depuis par les ports 279, 281 et 466) : fondus et changements de caméra à regarder à l'étape 5.
- **En-têtes de surface (brume qui clignotait)** : valeurs de la base d'abord. Sa clé `banjo_renut_all_surface_headers` demande
  `banjo_renut_chain_reuse` coupée, or `banjo_renut_fast_draw` en dépend (draw.cpp, FdlWordMake : kFwOn) : plus aucun dessin
  par le chemin court. Le défaut peut revenir même sans fil de rendu : les dessins attendent par rangées (`renut_direct_batch`) et relisent
  l'en-tête en partant. À contrôler à l'étape 4 sur la scène connue (Edward de dos, menu d'attaque ; objet 412139C0, formats 20
  et 34). Greffe prévue s'il revient : quand une liaison apporte un en-tête différent pour la même adresse, exécuter d'abord les
  dessins en attente (avec un fil de rendu : faire passer le nouvel en-tête par sa file), noter le nouveau et couper la chaîne ;
  le rendu lit l'en-tête noté, pas la mémoire du jeu. Quelques fois par image, sans rien ajouter à chaque dessin.
- **Image identique à la 1.0.0** par défaut. Tout ce qui la change est une clé à part, montrée en captures avant.
- Une clé éteinte dans la base le reste, sauf celles nommées ici.
- Formes de calcul non exactes : seulement après leur recensement sur notre jeu.

## 8. Étapes

| | Étape | Preuve attendue |
|---|---|---|
| 1 (**faite le 2026-12-30**) | Scripts Linux, retrait de la couche Katamari, noms du jeu | configuration CMake sans erreur : obtenue pour le PC ; pour la Switch avec des fichiers provisoires à la place du code généré et des shaders (étapes 2 et 5) |
| 2 (**faite le 2026-12-30**) | Génération du code avec notre manifeste ; contrôle des conventions d'appel | 0 erreur d'analyse, 0 branche inconnue : obtenu, avec les 30 080 fonctions de la 1.0.0, 0 table de saut tronquée, et le code du jeu compilé seul sur PC sans erreur |
| 3 (**faite le 2026-12-30**) | Accroches Direct3D et structure du device ; première image sur PC | écran titre, puis mission 1 : obtenus à 60 images/s, avec deux greffes de l'étape 4 faites d'avance (Sleep(0), lecture des fichiers) |
| 4 (**faite le 2026-12-30**) | Greffes de la liste A | sur PC, aux mêmes images que la 1.0.0 : obtenu (notes ci-dessous) |
| 5 | Version Switch avec un paquet de shaders fait sur PC, dans l'émulateur | missions 1 à 3, 0 erreur fatale, captures comparées |
| 6 | Traduction par la console : 9 passes reprises de ds2-nx, 26 écrites, installation de zéro | même texte que le PC, octet pour octet, sur les 176 shaders ; puis installation complète dans l'émulateur |
| 7 (**faite le 2026-12-31**) | Recensements, natifs reconnus, copies en masse | garde-fou à 0 différence : obtenu sur PC, dans l'émulateur (missions 1 à 3) et sur la Lite (mission 1) ; natifs reconnus mais pas posés (notes ci-dessous) |
| 8 | .nro de mesure et **partie groupée sur la console** | contre la 1.0.0 : images/s à définition et nombre de dessins égaux, temps GPU, défauts vus ; `renut_direct` à true puis à false |
| 9 | Collecte PGO (seconde partie), .nro final | avant une release seulement |
| 10 | `git diff` avec la base : chaque écart nommé dans `docs/ultimate-sync.md` ; note des corrections utiles à la base ; reprise de ses commits arrivés entre-temps | |

Après quoi `syncing-a-port-prompt.md`, demandé au départ, devient utilisable tel quel.

### Notes de l'étape 2 (2026-12-30)

- Contrôles : `read_before_write.py --noreturn=826A5E10` : 6 fonctions (82258F78, 8225A818, 8225EAC0 : chemins du jeu déjà laissés
  ainsi dans la 1.0.0 ; 8239BEC0 et 8239C250 : effacements ; setjmp) ; `non_argument_audit.py` : 307 entrées, le résultat d'octobre ;
  `cc_entry_census` et `cc_exit_census` : rien ; `built_ptr_scan`, `data_code_ptrs` : 0 candidat.
- **Depuis le 2026-12-30 au soir, la machine distante est `incus`** (`tools/linux/distant.sh`, ex ryzen.sh) : les durées « sur ryzen » de ce
  document sont à multiplier par 1,7 environ.
- Durées sur ryzen : génération 5 s, passes 8 min, compilation du code du jeu 9 min. `tools/linux/codegen.sh` part d'un dossier vide ;
  après un changement des accroches (étape 3), tout refaire.
- Pour l'étape 3, `tools/unhooked_d3d_check.py` dit déjà : `off::SegmentWrite` = **0x3440** (0x3430 chez Katamari) ; fonctions qui écrivent
  des paquets et n'ont pas d'accroche : 82345BD8, 8234FA78, 8234FF10, 823503D0, 82350718 (BeginZPass, EndZPass ou voisines) ;
  826BD808, 826BDD00, 826BE2D0, 826BE6B8, 826BEB10, 826BEF88 (dessins). Une partie disparaîtra avec nos adresses.

### Notes de l'étape 3 (2026-12-30)

- 330 accroches liées, 0 contournée, 0 fonction Direct3D sans accroche ; les 222 accroches d'états concordent avec les tables du jeu.
  Aucune forme spéciale pour les verrous (pas de second argument inutilisé) ; SetGammaRamp et SetPWLGamma : formes `_flags_hook`.
- Essai sur ryzen (scénario rapide, 150 s) : logos, écran titre, menu, nouvelle partie, mission 1, tutoriels, choix d'arme ; 60
  images/s ; ni erreur, ni shader manquant, ni lecture sans tampon.
- Contre la version PC de la 1.0.0, même scénario : même image ; sur les écrans fixes, luminosité égale à 1 niveau près une fois la courbe du jeu
  allumée (`banjo_renut_game_gamma`). Comparaison faite à la seconde près seulement : l'angle de caméra d'Edward est tiré au hasard à chaque
  partie, et la comparaison au pixel demande les captures à une image exacte (étape 4).
- Pas encore vus : le combat lui-même (le scénario s'arrête à « Hit Rate is 0 »), les fondus, les missions 2 et 3, le son (coupé
  pendant l'essai). Le dessin rapide, le relais des couleurs et les objets de la base n'agissent qu'avec deko3d : étape 5.
- Cycle après un changement d'accroche : 17 min sur ryzen (génération et passes 8, compilation 9).

### Notes de l'étape 4 (2026-12-30)

- Greffes écrites dans app/src/opdarkness (liste et raisons : docs/ultimate-sync.md). Abandonnées : od_crt (natifs de la base, étape 7),
  od_copies (copies localisées, étape 7), la découpe des ombres par distances (mode 1), le régulateur de définition de la 1.0.0 (celui
  de la base suit déjà le temps du processeur ; réglages dans app/opdarkness_switch_defaults.toml, à juger à l'étape 8).
- 396 adresses accrochées, 0 contournée. Contrôles sur PC, mission 1 : matrices 16,8 millions d'appels, comptes 46 millions, compresseur
  17 millions d'échantillons au-dessus d'un seuil abaissé pour l'essai : 0 écart. Un écart au démarrage du compresseur (1 sur 32 768) :
  réglages de l'objet réécrits par un autre fil pendant la comparaison ; échantillons identiques. Dans une partie normale, aucun son ne
  dépasse le seuil : log10 et pow ne servent que dans cet essai.
- `renut_direct_verify` : 0 différence (190 000 contrôles par bilan de 10 s). 60 images/s, second fil en place, mixage sans trou.
- Images exactes : `tools/linux/entrees_script.py` écrit un fichier d'entrées repéré par images, rejoué dans les deux versions
  (`--od_rejouer`, `--od_rejeu_horloge=images`, `--od_vblank_par_image` ; 1.0.0 : `--vblank_per_swap`, `--od_pause_images` = image + 1).
  Écran titre : écart moyen 0,07 niveau ; menus des missions 2 et 3 : 0,00 à 0,02. En 3D les parties gardent quelques images de décalage
  (chargements, vidéos) : interface, sol et brume se superposent, il reste les contours.
- Sauvegardes de la 1.0.0 lues. Vus : missions 2 et 3 jusqu'au début du combat, bâtiments de la mission 2 ; mission 1 en passant les
  tours : tirs, dégâts, soin, explosion, montée de niveau, mort du lieutenant, fusil du tireur d'élite.
- Brume (Edward, menus et grille) : 684 images successives, aucun clignotement (les deux seuls sauts de luminosité : la caméra qui recule) ; la greffe des en-têtes de surface n'est pas nécessaire sur
  PC : sans fil de rendu, l'en-tête est lu au moment du dessin. À revoir avec deko3d (étape 5).
- Pas vus sur PC, par nature : le verrou de l'attente à délai nul, les fils audio sur le cœur du système, le boost des chargements, l'effet
  du test alpha tolérant (défaut propre au GPU de la Switch) : étapes 5 et 8. Le son n'a pas été écouté (essais muets).

### Notes de l'étape 5 (2026-12-30, en cours)

- Shaders sur ryzen (`tools/linux/switch_shaders.sh`, 63 s) : 176 sur 176 compilés. .nro : `tools/linux/build_switch.sh` (~5 min).
- Quatre défauts propres à la Switch, trouvés à la compilation ou dans l'émulateur, corrigés :
  1. `PutRecord` : notre dernier morceau du device fait 8 octets, la boucle NEON de la base en attendait 16 (à signaler à la base) ;
  2. sauvegardes de la 1.0.0 : dossier `opdarkness/` à côté du .nro ;
  3. **second fil** : les fonctions du jeu lisent leurs registres par x27 sur la Switch (`rex/ppc/fixed_ctx.h`) ; le fil d'aide y entrait
     par un appel brut, donc x27 à zéro : plantage à la première scène 3D. Tout appel d'une fonction du jeu **par adresse** depuis nos
     fichiers passe par `rex::ppc::CallGuest`. Contrôles : `tools/fixed_ctx_check.py app/out/switch/renut --src app/src` (0) et une
     compilation `-DRENUT_FIXED_CTX_CHECK=ON` (dossier app/out/switch-check), qui s'arrête en nommant la fonction ;
  4. captures d'essai : `std::thread::detach` n'existe pas sur la Switch (arrêt du jeu).
- Émulateur sans micrologiciel : `menu_shared_fonts = false` (mis d'office par `tools/linux/ryujinx.sh`), sinon il s'arrête.
- **Essais sur la Lite (mission 1 rejouée, 0 FATAL)**, même parcours, GPU par image en combat :
  | version | GPU | ombres portées |
  |---|---|---|
  | 720 lignes fixes (la définition dynamique n'agissait pas) | 15,9 ms | 3,5 ms |
  | définition dynamique active (585 à 720 lignes sur ce parcours) | 13,5 ms | 2,4 ms |
  | + sortie après le rejet | 13,4 ms | 2,0 ms |
  | + triangles écartés | 12,9 ms | 1,1 ms (2,9 -> 1,2 million de pixels) |

  54 à 60 images/s. Image : mêmes scènes à l'œil avec et sans les triangles écartés, mais **pas de preuve au pixel** (deux parties sur
  la console dérivent de quelques images) ; l'argument est géométrique : un triangle dont les 3 sommets sont hors du même plan n'a que
  des pixels que le shader rejette.
- **Démarrage repris de ds2-nx** (demande de l'utilisateur, 2026-12-30 ; app/src/opdarkness/od_demarrage.cpp) : liste des 5 301 fichiers
  faite depuis l'image disque (`tools/opdarkness_file_list.py`). Lite : contrôle complet de 4,4 Go en 90 s au premier lancement, rien
  ensuite ; 196 pipelines préparés en 0,1 s quand le cache est plein. Dossier absent : message, puis sortie propre (Lite). Fichier abîmé
  ou absent : trouvé et nommé (émulateur). L'écran servira à l'installation des shaders de l'étape 6.
- `renut_deko3d_uam_zero_skip` essayé et écarté : matériaux inchangés, interface deux fois plus lente.
- Pistes GPU restantes : PS E3871126 (16 lectures pour une moyenne 4x4 : 4 lectures bilinéaires, ~0,7 ms ; l'arrondi change, image à
  faire approuver) ; copie de profondeur faite deux fois par image (~0,4 ms). Ensuite le fil de dessin limite (étapes 7 à 9).

### Notes de l'étape 6 (2026-12-30)

- **Chaîne en C++** (app/src/opdarkness/shaders) : 176 shaders, 0 écart avec les scripts de la base à chaque étape
  (`od_chaine_deko3d`, puis `tools/od_chaine_verif.py`). Le .nro se compile avec `-DBANJO_RENUT_RELEASE_SHADERS=ON` : aucun shader du
  jeu dedans (contrôlé ; seules 5 empreintes, celles des shaders allégés).
- **Allocateur des fils de traduction** : la zone unique de 256 Mo, reprise de la 1.0.0, était pleine avec trois gros shaders à la fois ;
  chaque allocation la parcourait alors en entier sous un verrou (54 % du temps relevé au profileur). Zones de 16 Mo prises une à une :
  176 shaders en 21,6 s au lieu de 51,2 (PC, 3 fils). Il en faut jusqu'à 592 Mo dans l'émulateur ; 224 Mo restent pris jusqu'à la fin de ce
  lancement-là (objets statiques nés dans ces fils), rien aux lancements suivants.
- **Installation de zéro dans l'émulateur** : 166 shaders, 0 échec, paquet identique à celui du PC octet pour octet.
- **Installation de zéro sur la Lite** (dossier d'essai à part) : recherche 12,1 s, traduction 68,1 s, compilation uam des 166 variantes
  passe-partout 259,3 s, soit **5 min 40** (1.0.0 : 6 min 20) ; 0 échec, paquet identique à celui du PC, 1,68 Go du tas jamais demandés.
  uam n'occupe qu'un cœur (il n'est pas réentrant) et fait les trois quarts de l'attente.
- **Mission 1 rejouée sur la Lite** (mêmes entrées et mêmes réglages qu'au dernier essai de l'étape 5, shaders intégrés : 12,90 ms de GPU par
  image en combat) : 13,38 ms à la première partie, qui compile encore 151 variantes et 5 shaders en tâche de fond, puis 12,99 ms ;
  54 à 60 images/s, 0 FATAL, 1,43 Go du tas jamais demandés. 5 shaders manquants traduits pendant la partie, en 1,4 à 4,7 s chacun.
- **Shaders manqués par la recherche (corrigé, d8ea8af8)** : ces 5 shaders, et ceux des notes précédentes « compilés par le jeu », sont en fait
  dans les .igb, à des adresses qui ne sont pas des multiples de 4 ; la recherche avançait de 4 en 4. 201 shaders au lieu de 166 (25 jamais vus
  auparavant). Le défaut existe dans la 1.0.0 : ombres et personnages incomplets quelques secondes à la première partie. Les chiffres
  d'installation ci-dessus sont ceux des 166.
- **Recueil des pipelines** (demande de l'utilisateur, comme ds2-nx ; `tools/opdarkness_recueil.py LISTE...` -> od_recueil.inc) : 352 pipelines
  des missions 1 à 3 intégrés au .nro (2,9 Ko : empreintes et réglages de dessin, ni shader ni donnée du jeu), préparés derrière l'écran
  d'installation. L'outil ajoute la forme « définition réduite » (540p, 360p) de chaque pipeline : l'émulateur, réglé en définition fixe, ne la
  note pas. Pour une mission inconnue, les deux autres couvrent 72 à 93 % des pipelines : ajouter les `pipeline_list.bin` des parties
  suivantes (le fichier n'existe que si la partie a demandé un pipeline absent du recueil).
- **GPU à 307 MHz à la première partie (corrigé, d1fdcd92)** : le contrôle des 460 MHz se faisait sous le mode accéléré de l'installation, qui
  tient le GPU à 76,8 MHz. Le mode accéléré attend maintenant ce contrôle (1,5 s au démarrage).
- **Lite, installation de zéro avec tout cela** (console-8, contrôle des fichiers coupé : ~90 s de plus) : recherche 12,1 s, traduction 69,7 s,
  201 shaders dont 184 variantes passe-partout en 257,9 s, recueil 21,6 s : **6 min** ; 0 échec, 0 FATAL. Première partie de la mission 1 :
  460,8 MHz, 1 variante compilée en fond (151 avant), 13,54 ms de GPU par image en combat (15,15 à 307 MHz), 1 014 Mo du tas jamais demandés.
- **Émulateur, première partie** : mission 1, 1 variante en fond (recueil de 221) ; mission 2, 0 (recueil de 352), personnages complets dès leur
  arrivée ; mission 3, mêmes images qu'à l'étape 5 jusqu'au début du combat seulement (les entrées s'arrêtent là).
- **Barre** : pesée par la taille des shaders, la recherche ne compte plus que pour 15 % (mesuré : 12 s sur 80).
- La console ne laisse pas lire le journal tant que le jeu le tient ouvert : `out/lite/zero.sh` se règle à la durée, pas au contenu du journal.
- **PS E3871126 en 4 lectures** (8786c64b ; `od_retouches` réglage `moyenne`, `od_chaine_deko3d --sans-moyenne`, `OPDARKNESS_MOYENNE=0` pour
  l'ancien ; **actif, image approuvée par l'utilisateur le 2026-12-30** ; paquet `opdark-glsl-022`, refait depuis un paquet 021 dans l'émulateur) : réduction 4x4 de l'image, qui ne sert qu'au flou des lointains. Une lecture au filtre
  linéaire entre quatre points rend leur moyenne ; le filtre du moteur est pris en liant la texture sans le mot du filtre du jeu (`texb=0:0:65535`).
  Lite, mission 1, 720 lignes : 1,03 -> 0,40 ms par image (GPU 13,95 -> 13,24 ms, 15 relevés chacun). Écarts avec le jeu, les deux calculs faits
  dans la même image et marqués en violet (contrôle « tout violet » fait) : 720, rien au-dessus de 0,6 niveau sur 255 (Lite, 14 images ;
  émulateur, 43) ; 630, plus de 8 niveaux sur 1,1 % de l'image au plus ; 540, 0,8 % (plus de 2 niveaux : 9,3 %) ; 450, 0,14 % ; 360, rien au-dessus
  de 2. Vues : out/e387/vues (non versionné).
- **Paliers jusqu'à 360 lignes** (plancher choisi par l'utilisateur, déjà le réglage livré) : tous passés sur la Lite
  (`banjo_renut_dynamic_test_s = 7`), image correcte, 0 FATAL. GPU en combat, mission 1 : 720, 12,3 à 16,2 ms ; 630, 9,4 à 13,3 ; 540, 7,4 à 10,8 ;
  450, 5,9 à 8,3 ; 360, 5,7 à 7,1.
- Pièges des essais : bornes basse et haute égales = définition fixe de 720 (prendre `banjo_renut_render_height_*` avec la dynamique coupée, et lire
  l'échelle dans le journal) ; les captures ont la taille de la définition réduite ; deux parties ne se comparent pas point par point (animations
  décalées) : comparer deux calculs dans la même image.

## 9. Risques

1. **Aucun gain garanti.** Nos combats sont limités par le processeur, et la 1.0.0 a déjà les principales reprises. Le gain
   se mesurera à l'étape 8 ; deux parties identiques diffèrent déjà d'environ 8 %. La 1.0.0 reste le repli.
2. Structure du device 6534 : une erreur de décalage donne une image fausse ou un plantage. Contrôle : relecture de l'état
   comparée au jeu sur PC.
3. Les 26 passes C++ (étape 6) : le plus gros morceau d'écriture. Repli : installer avec les passes déjà portées, au prix
   de shaders plus longs, et ajouter les autres ensuite.
4. Défauts d'image déjà corrigés chez nous qui peuvent revenir : brume, triangles étirés, bâtiments troués, fusil du
   tireur d'élite. Chacun a son point de contrôle dans les captures ; les bâtiments ne se voient que sur la console.
5. Le second fil dépend de l'ordre exact des appels du jeu : essayé en dernier, coupable par une clé.

### Reprise de la base 172efc30, ports 2219 à 2632 (2026-12-30, avant l'étape 7)

- Fusion par `git cherry-pick --no-commit` des deux commits ; six conflits, surtout des fins de ligne. Nos ajouts comptés ligne à ligne
  après coup : aucun perdu.
- Notre code à suivre : `RuntimeShaderReady` (`NoteInPlaceShader` a un paramètre de plus : `RenewInPlaceShader`), `AddReleaseList` (liste
  lue d'un bloc), passe `rawvin` (formats 22 et 23). Marque du paquet : `opdark-glsl-023` ; `od_chaine_verif.py` : 0 écart sur 201. Le
  XenosRecomp de la base a changé, mais rend le même texte pour nos 201 shaders.
- Tests de la base (`tools/tests`, 645) : prévus pour Windows. Comparés à la base intacte : seuls diffèrent chez nous ceux qui lisent les
  listes ou les adresses de Katamari (port_natives, switch_hot_bulk_pgo, localize_batch1, declined_body).
- PC contre la version d'avant, mêmes entrées : menus au pixel près ; missions 1 et 2 pareilles à l'œil, combat et bâtiments compris (caméra
  décalée de quelques images, vidéos lues en temps réel) ; mission 3 : dialogues seulement (le rejeu s'arrête au chargement du combat).
- Ryujinx, installation de zéro (.nro console-10) : 201 shaders, 0 échec, paquet identique à celui du PC ; recherche 13,9 s, traduction
  71,4 s, 184 variantes en 281 s (255 s avant ; deux jeux PC et une compilation tournaient), 352 pipelines du recueil en 16,4 s ; mission 1
  jusqu'à l'image 9000, 0 FATAL.
- Contrôle `tools/fixed_ctx_check.py app/out/switch/renut --objdump <objdump de devkitA64>` (dans le conteneur) : 0 et 0 ; il a trouvé deux
  de nos vérificateurs (od_comptes, od_matrices) qui appelaient le jeu sans `rex::ppc::CallGuest`. À refaire après chaque compilation Switch.
- **Ordre après une reprise de la base** : `build_pc.sh` seul d'abord (il refait le générateur, puis le code du jeu), `build_switch.sh`
  ensuite ; jamais les deux ensemble, la version Switch lirait un code à moitié écrit. Si clang dit qu'un en-tête du système a changé
  depuis l'en-tête précompilé : effacer les `*.pch` de out/host et app/out/pc.

### Notes de l'étape 7 (2026-12-30 au soir et 2026-12-31)

- **Recensements** : tableau et verdicts dans docs/opdarkness-near-exact.md. Scripts d'incus : out/base2632/recensement.sh, suite2.sh.
- **Appels indirects** : app/indirect_promotions.txt, indirect_no_cache.txt (50 sites), indirect_busy.txt (69 sites), tirés du passage 1.
- **Copies en masse** : 1 249 fonctions (620 dans la 1.0.0), `tools/od_liste_copies.py` sur quatre parties de la 1.0.0 (profils et programmes
  dans out/profils d'incus).
- **Natifs de la base** : `tools/natives_find.py` en reconnaît 494 (388 sûrs, 106 à vérifier ; out/natifs, ici). 64 sont dans la liste des copies,
  avec 3,1 % de ses échantillons, surtout le son : après les copies. Les plus chauds : 82898348 (S8291AD10 de PGR4, pas compté),
  82609590 et 82609B48 (90 % et 147 % des cycles de leur copie chez Katamari : non), 828A9120 (82929768 de PGR4, version rapide).
- **Défauts de la base trouvés** (docs/ultimate-sync.md) : compteur CG-13, alignement des piles pendant les vidéos, mémoire partagée entre
  deux jeux lancés au même instant sur PC.
- **`RENUT_RSQRT_ONE_STEP`** : resté à ON dans nos dossiers de compilation alors que la base l'a éteint (port 2241 : 2D rognée dans Tekken 6). OFF
  désormais ; `tools/linux/options_cmake.py` montre ces oublis. **console-11.nro a encore ON et l'alignement 16 : ne pas le donner à
  l'utilisateur, refaire un .nro.**
- `od_comptes_verif` tient maintenant le verrou de l'objet pendant la comparaison (10 faux écarts sur 4,2 millions d'appels avant).
- Piège : poser une liste (copies, appels indirects) pendant que ninja tourne ne sert à rien, il a déjà décidé quoi refaire. Lancer
  out/copies/faire.sh (codegen.sh complet, puis build_pc.sh).

#### Suite du 2026-12-31 : contrôles des 1 249 copies

- **PC, garde légère** (64 premiers appels de chaque copie par fil, puis 1 sur 256 ; combat vérifié sur les captures) : missions 1, 2, 3 : 0 FATAL,
  0 différence ; 963 / 934 / 995 copies atteintes, 785 677 / 453 903 / 328 815 appels comparés ; [comptes] et [matrices] à 0 écart.
  `banjo_cpu_verify=true` contrôle **tous** les appels quels que soient les deux autres réglages : le jeu ne dépasse pas l'introduction.
- **Lectures réunies** (`banjo_hot_merged_loads_verify`) : 1 048 576 contrôlées sur les trois missions, 0 écart.
- **Switch, garde dans l'émulateur** (`app/out/switch-garde`, options de tools/build_switch_guard.bat) : mission 1 jusqu'au combat, 0 plantage,
  0 différence, 958 copies atteintes, 736 072 appels comparés, 16,8 M de matrices et 21 M de comptes à 0 écart. Missions 2 et 3, jusqu'à la carte de la mission (cinématique,
  premier tour) : 0 plantage, 0 différence, 935 et 937 copies, 408 983 et 286 954 appels. Avec la garde, les chargements plus lents décalent les entrées rejouées : il
  a fallu les étirer **sans allonger les appuis** (5 images pour les menus, sinon un appui compte double) : out/copies/etirer.py d'incus.
- **Lite, version avec garde** (le vrai processeur ARM ; l'émulateur traduit ce code pour un PC) : mission 1 en combat, 7 min, 0 FATAL, **0 différence**, 961 copies
  atteintes, 736 096 appels comparés, 21 M de comptes à 0 écart. C'est la preuve attendue de l'étape, pour ces copies-là.
- **Version normale dans l'émulateur** : introduction et vidéos laissées entières jusqu'au premier tutoriel, 0 erreur. fixed_ctx_check 0 et 0,
  copy_writeback_check 0, hidden_args_test 0.
- **Lite, mission 1 rejouée, .nro compressé (18,7 Mo, premier essai sur une vraie console : il marche)** : 0 FATAL, image correcte. Contre
  console-11 (sans copies ; il diffère aussi par la base d3cc119d et les formes #5, #17, #41), une partie avant, deux après, processeur à 1 020 MHz :

  | Dessins par image | Images/s | Fil de dessin, ms par image | Tous les fils, ms par image | GPU, ms par image |
  |---|---|---|---|---|
  | 300 à 375 | 57,6 -> 59,3 et 59,5 | 9,9 -> 8,5 et 8,3 | 24,6 -> 19,3 et 18,8 | 12,9 -> 12,6 |
  | 375 à 450 | 54,0 -> 59,2 et 59,4 | 11,8 -> 9,1 et 8,9 | 27,8 -> 20,5 et 19,7 | 13,8 -> 13,3 |
  | 450 et plus | 52,6 -> 58,5 et 58,4 | 12,6 -> 9,8 et 9,9 | 29,7 -> 21,5 et 21,7 | 14,1 -> 13,6 |

  Outils : out/lite/compare.py et fils.py (non versionnés). Dans la version normale les copies sont en place : `banjo_cpu_native_bulk = false` n'y
  fait rien, une comparaison demande deux .nro.
- **Défauts de la base trouvés et corrigés ce jour-là** (docs/ultimate-sync.md) : remplissages en masse non annoncés à la garde, adresses des
  recensements sous Linux, `REX_PICK`, routines d'appel qui supposent `x27` (version avec garde), fausse alerte de hidden_args_test.
- **Code régénéré avec les outils à jour** (12 h 10 à 12 h 54, out/copies/regen.sh d'incus) : sur 2 786 fichiers, l'en-tête diffère de la version retouchée à
  la main par une ligne de commentaire et quatre copies par des numéros de variables (out/copies/comparer_code.py). Le .nro recompilé avec ce code est
  **identique octet pour octet** à celui mesuré sur la Lite (renut.nro 2a44f055, gardé aussi dans out/copies/nro-e8). La version PC, sans le contrôle des
  lectures fusionnées, joue la mission 1 jusqu'à l'attaque d'Edward et à l'arrivée du tireur : 0 erreur, 0 différence.
  Piège : la compilation ne voit pas un changement fait dans tools/ seul ; codegen.sh puis build_pc.sh refait tout deux fois (l'exemplaire du générateur
  n'est pas le même).
- **Boucles vers elles-mêmes** (tools/find_self_loops.py, attentes que le compilateur aurait figées) : 72 dans le programme, 29 fonctions du jeu. Toutes viennent des
  31 `b .` du jeu lui-même (arrêts volontaires), 5 par une fonction intégrée dans son appelant (82151528, 82332340, 823327B8) : rien de figé.
- **`kernel_handle_lookup_striped` allumé** dans app/opdarkness_switch_defaults.toml. Deux parties dans l'émulateur avec, deux sans : 0 erreur ; les combats
  divergent dès le premier tour, **aussi entre deux parties aux mêmes réglages** (tirs et ordre des tours au hasard) : un « Game Over » d'un rejeu ne prouve rien.
- **.nro de la fin de l'étape 7** : out/copies/nro-e9 (incus) et out/lite/nro-e9 (ici), renut.nro 7274415e : le code mesuré le matin, plus ce réglage. Sur la
  Lite, mission 1 en combat, 6 min : 0 FATAL, 0 erreur, 58,8 images/s de 375 à 450 dessins et 58,4 au-delà (59,2 et 58,5 le matin : égal au bruit près).
- **Natifs de la base laissés de côté** : 494 reconnus, 64 dans la liste des copies, environ 3 % des échantillons ; à reprendre si le processeur limite encore.

### Notes de l'étape 8 (commencée le 2026-12-31)

- **Fil de rendu, `renut_direct` true ou false** (Lite, .nro nro-e9, mission 1 rejouée, 345 s par partie, trois cœurs car lancée par Sphaira, processeur à
  1 020 MHz ; combat = relevés de 10 s à 300 dessins par image et plus) :

  | Partie | Images/s | Images manquées par minute | 1 % les plus lentes | Pire relevé |
  |---|---|---|---|---|
  | sans fil de rendu (e7-copies2) | 59,18 | 46 | 44,7 | 56,5 |
  | sans fil de rendu (e9-final) | 59,04 | 54 | 43,2 | 55,9 |
  | sans fil de rendu (e8-direct) | 59,22 | 43 | 44,3 | 57,8 |
  | **avec fil de rendu** (e8-fil) | 59,66 | 17 | 47,2 | 59,4 |

  À 450 dessins et plus : 59,6 images/s contre 58,4 à 58,7 ; fil de dessin du jeu 7,6 ms par image contre 9,7 à 10,2 ; tous les fils 22,8 ms (540 dessins)
  contre 21,2 à 22,3 (469 à 512 dessins). Délai manette -> affichage (médiane) 9,0 ms contre 10,4 et 11,6. 0 erreur, images correctes. Une seule partie avec
  le fil de rendu ; missions 2 et 3 et quatre cœurs (raccourci de l'écran d'accueil) pas essayés. Règle du plan (partie 7) : garder ce qui tient le mieux 60.
- **Décision de l'utilisateur (2026-12-31) : fil de rendu allumé** (`renut_direct = false` dans app/opdarkness_switch_defaults.toml ; il remplace le choix du
  2026-12-30, partie 7). **.nro pour sa partie : nro-e10** (renut.nro 790e8cef ; out/lite ici, out/copies sur incus). Dans l'émulateur, missions 1 à 3 au
  combat : 0 plantage, 0 erreur (mission 2 : menu du premier tour ; mission 3 : choix d'une cible). Sur la Lite, le même code avec ce réglage donné par
  le fichier (e8-fil). Entrées à rejouer : out/entrees pour la version normale (combat vers l'image 19 500 à 21 600), les entrées étirées seulement avec la garde.
- **Installation sur la Lite à la place de la 1.0.0 (2026-12-31, accord de l'utilisateur)** : operation-darkness-nx.nro = nro-e10 ; la 1.0.0 (d89300e4), ses
  shaders et la sauvegarde copiés et vérifiés dans `version-1.0.0/` du même dossier de la carte, et ici dans out/lite/carte-avant-e10-20261231. Préparation :
  fichiers 86 s, shaders 11,9 + 70,8 s (201, 0 échec), variantes 242,5 s, 594 pipelines 31,5 s, soit 6 min environ ; ensuite démarrage direct. Quatre cœurs
  par le raccourci (`process cores 0xF`), écran titre à 60 images/s. Revenir à la 1.0.0 : remettre les
  fichiers de `version-1.0.0/` dans le dossier du jeu, sauf son dossier `opdarkness` (la sauvegarde d'avant : elle écraserait la progression faite depuis).
- **Défaut trouvé en l'installant, corrigé : mise à jour depuis la 1.0.0 sans préparation des shaders.** Le deko3d_glsl.bin de la 1.0.0 est un paquet de
  version 1 (les textes seuls) ; `Open()` le prenait bien que ce .nro n'ait pas la table des shaders, `PackageAvailable()` répondait oui et la console sautait
  la préparation : tout traduit pendant la partie (44 shaders jusqu'au titre). `Open()` ne prend plus un tel fichier que si le .nro a sa table. Émulateur, fichiers
  de la 1.0.0 en place (out/maj/essai.sh sur incus) : nro-e10, défaut reproduit (23 traduits en jeu) ; **nro-e11** (43c14504, out/lite et out/copies), 201
  shaders préparés, 0 traduit en jeu. nro-e10 marche sur la Lite parce que l'ancien fichier a été retiré à la main ; **la version à publier : nro-e12 ou après**.
- **Manette ajoutée = joueur 2, sans profil : corrigé, accord de l'utilisateur le 2026-12-31.** Sur la Lite, les boutons de la console sont le joueur 1, une
  manette sans fil (ou celle de swkit) le joueur 2 ; START avec elle donnait « Unable to save or load data without a gamer profile ». Maintenant
  `input_single_player = true` (port 552 de la base) dans app/opdarkness_switch_defaults.toml ; la section [input_p2], sans effet dès lors, retirée du fichier du
  joueur. **nro-e12** (8f26d8ef, out/lite et out/copies) = nro-e11 avec ce réglage ; Ryujinx avec deux manettes : les deux sont « player 1 » (avant : 1 et 2),
  0 erreur ; la sauvegarde de la 1.0.0 (Le Havre, niveau 6) apparaît dans Load Game et se charge. **Pas encore vu : START appuyé avec la seconde manette** (l'écran
  virtuel d'incus n'a pas de clavier ; ne pas y simuler de clic : `xdotool click` a fait redémarrer son serveur X) ; à voir sur la Lite avec swkit.
  Script de manette dans l'émulateur : l'écran titre arrive vers 38 s ; « 42:START,48:DOWN,51:A,57:A,63:A » charge la sauvegarde.

#### Reprise après la partie (arrêt du 2026-12-31 au soir ; partie de l'utilisateur prévue le 2027-01-01)

État : nro-e10 sur la Lite, nro-e12 prêt mais pas installé, rien en cours sur incus, Lite non réservée. Les journaux renut_001 à renut_003 de la carte sont ceux de
l'installation ; la partie de l'utilisateur commence à renut_004.

1. **Copier d'abord, sans rien effacer**, dans out/lite/partie-<date>/ : logs/, logs/rex/, opdarkness/ (sauvegarde), pipeline_list.bin. `rex_profile.log` ne garde que
   le dernier lancement et `rex_profile.prev.log` celui d'avant ; les renut_NNN.log restent tous (une longue partie peut être coupée en renut_NNN.1.log, etc.).
2. **Lire** : plantage (rex_crash.log), FATAL, erreurs ; `process cores 4 (mask 0xF)` ; « Render thread started » ; lignes « BLOCKING » (variantes compilées pendant le jeu :
   compléter le recueil avec le pipeline_list.bin de la partie, `tools/opdarkness_recueil.py`) ; « dynamic resolution: 3D at N lines ».
3. **Comparer à la 1.0.0** : `out/lite/compare.py <journal 1.0.0> <journal>` (images/s et GPU par tranche de dessins). Les mesures sont actives d'origine, sans rien ajouter
   au toml. Journaux de référence, branche renut : out/switch-logs-mesure-fma-20261113 (même code que la 1.0.0) et out/switch-logs-final-20261110.
   - **Les pauses faussent la référence du 13 novembre** (relevés très longs, console en veille : 4,3 images/s à 75 dessins) : ne garder que les relevés de 10 s.
     Chiffre déjà filtré : 50,3 images/s à 540p de 450 à 700 dessins.
   - **gpu_definition.py et temps_definition.py** (out/outils-essais, branche renut) **ne lisent pas le nouveau journal** : ils cherchent « [res] dynamic » et affichent
     « 720p 100 % » quoi qu'il arrive. Suivre les lignes « dynamic resolution: 3D at N lines » (paliers 360, 450, 540, 630, 720).
   - Deux parties identiques diffèrent d'environ 8 % : ne rien conclure en dessous.
   - `fils.py` croise rex_profile.log et le journal ; pas d'échantillons par fonction (témoin stacks_profile.flag absent de la carte).
4. **Avec l'utilisateur** : image, son, fluidité, sauvegarde ; tirs et tours ennemis des missions 2 et 3 (CG-13 n'y a pas été vu).
5. **Manette ajoutée** : nro-e12 dans essai-ult/, START avec la manette de swkit ; attendu : pas de « Unable to save or load data without a gamer profile ».
6. Ensuite, avec son accord : installer nro-e12, étape 9 (collecte PGO avant une publication), étape 10 (écart avec la base, défauts à signaler).

#### Partie de l'utilisateur, 2027-01-01 (nro-e10 sur la Lite, mission 6 entière) : « tout est OK »

Un seul lancement, 9 h 57 à 10 h 52 (54,6 min), par le raccourci. Journaux, sauvegarde et caches copiés : out/lite/partie-20270101 (partie.log = les trois morceaux de
renut_004 réunis, du plus ancien au plus récent : .2, .1, puis sans numéro). Rien effacé sur la carte.

- **Stabilité** : 0 plantage, 0 FATAL, 0 erreur (395 avertissements : lectures lentes et protections de pages) ; `process cores 0xF`, fil de rendu démarré.
- **Contre la 1.0.0**, relevés de 9 à 11 s seulement, mêmes filtres des deux côtés (pas les mêmes missions : l'écart dépasse de loin les 8 % entre deux parties) :

  | Dessins par image | 1.0.0, 10/11 | 1.0.0, 13/11 | nro-e10 | GPU nro-e10 |
  |---|---|---|---|---|
  | 300 à 450 | 56,3 | 55,3 | **59,7** | 13,5 ms |
  | 450 à 700 | 50,4 | 50,1 | **59,4** | 13,7 ms |
  | 700 et plus | 41,5 | 44,6 (2 relevés) | **59,4** | 14,0 ms |

  Combat : 272 relevés sur 326, 59,5 images/s en moyenne, pire relevé 54 environ ; 1 % les plus lentes 47,3 images/s. Fil de dessin du jeu 7,0 ms par image à
  584 dessins, processeur à 1 020 MHz.
- **Définition** : 720p 29 % du temps, 630p 38 %, 540p 30 %, 450p 2 %, **jamais 360p**.
- **À-coups** : en combat, 6 relevés sur 272 ont une image de plus de 50 ms, 3 de plus de 100 ms (194 et 143 ms à l'entrée en combat, 10 h 01 ; 228 ms à 10 h 48). Hors
  combat : vidéos du démarrage et chargements (397 ms à 10 h 50). Cause non cherchée.
- **22 variantes de shaders compilées pendant le jeu** (0,24 s chacune en moyenne, sur le fil de fond ; l'image passe par la variante générale en attendant). Chercher
  « run-time variant » : les lignes disent « blocking (prebuild waits) », en minuscules ; « BLOCKING » ne trouve rien.
- **Recueil complété** : 352 -> 387 pipelines. Piège : la liste de la console commençait par les 256 pipelines de la 1.0.0, convertis par le moteur, dont le format de
  sommets n'est jamais demandé (0 servi en 55 min) ; `tools/opdarkness_recueil.py --sans=<liste de la 1.0.0>` les écarte. Le moteur ne convertit plus une liste de
  version 4 ou moins (render/pipeline.cpp, `OD_RECUEIL`) : un joueur venant de la 1.0.0 ne les prépare plus pour rien.
- **nro-e13** (renut.nro a3ab4b93 ; out/lite ici, out/copies sur incus) = nro-e12 avec ces deux changements. Émulateur : mise à jour depuis la 1.0.0 (out/maj/essai.sh), 201
  shaders préparés, 387 pipelines préparés au lieu de 594 (nro-e11), 0 traduit en jeu ; mission 1 au combat, 0 FATAL, 1 variante compilée en jeu ; mission 2, 0 FATAL et
  0 variante, mais arrêtée à l'image 18 000, encore au menu de sauvegarde : combat pas vu.
- **Boutons de la Switch** (demande de l'utilisateur le même jour ; docs/opdarkness-boutons.md) : la planche des boutons et les pages du tutoriel sont redessinées au
  démarrage, d'après les images du joueur. Réglage `od_button_icons`. **nro-e15** (renut.nro 78747dea, ELF à côté ; out/lite ici, out/copies sur incus) = nro-e13 et ces
  boutons ; nro-e14 (346c7059) n'avait pas le tutoriel.
  - Émulateur : missions 1 (tirs, tours ennemis) et 2 (jusqu'au premier menu d'action, pas de tir), 0 FATAL, 0 variante compilée en jeu.
  - **Lite** (dossier essai-ult/, 2027-01-01 à 12 h 07) : shaders refaits par la console en 6 min, 387 pipelines sur 387 préparés en 20 s, 0 FATAL, 2 variantes compilées
    en jeu ; barres de menu, combat et tutoriel vus sur les captures. **START avec la manette de swkit : bon** (écran titre, puis menu en combat), donc
    `input_single_player` fait son travail sur la vraie console. Manette débranchée à la fin, réservation rendue.
- **nro-e15 installé sur la Lite le 2027-01-01 à 12 h 29** (accord de l'utilisateur) : operation-darkness-nx.nro = 78747dea, relu et comparé ; nro-e10, ses shaders et ses réglages
  gardés dans `version-nro-e10/` du dossier du jeu (copie ici, sauvegarde et journaux compris : out/lite/carte-avant-e15-20270101). Lancé par le raccourci : boutons dessinés en 0,7 s,
  629 pipelines prêts en 0,2 s, aucune préparation de shaders refaite, écran titre à 48 s, quatre cœurs (0xF), 0 FATAL, 0 erreur, 0 variante (renut_005.log). Sauvegarde et réglages inchangés.
- **Portraits blancs de la barre « Active » : pas un défaut de nro-e15.** C'est un éclair blanc quand la barre arrive (moins de 20 images, puis les portraits reviennent par-dessous et les barres
  de vie se remplissent). Le même dans les essais du 2026-12-30 de la branche, avec les boutons Xbox (refd-m2 image 19560, ult-m2 image 19800). Pas comparé à la 1.0.0 ni à la Xbox 360.
  Recherche dans toutes les captures : out/maj/eclair.py (incus). Piège : une première comparaison ne valait rien (nro-e10 arrêté sur « Overwrite previous data? », captures de nro-e15
  commencées après l'éclair) ; regarder les images avant de croire un « aucun trouvé ».
- **nro-e16** (renut.nro 1a60cde1, ELF à côté ; out/lite ici, out/copies sur incus) = nro-e15 + **« Press + button »** à l'écran titre, **« Press − »** dans l'inventaire (demande de
  l'utilisateur, docs/opdarkness-boutons.md) et **la correction d'un démarrage plus long de 9 s** que nro-e15 avait à chaque lancement (liste des fichiers jamais réutilisée à cause du fichier
  remplacé : défaut de la base). Émulateur : missions 1 et 2, 0 FATAL, 0 erreur, avec le fichier définitif (mission 1 jusqu'aux tours ennemis, mission 2 jusqu'au premier menu d'action ; 0 et 2 variantes compilées en jeu) ; titre et inventaire vus avec la sauvegarde
  de l'utilisateur ; fichiers gardés abîmés, réglage `xbox`, mise à jour depuis nro-e15 : bons. Lite (essai-ult/) : deux démarrages jusqu'au titre, liste relue en 9,1 s puis 0,57 s, 0 FATAL.
  **Installé sur la Lite le 2027-01-01 à 14 h 20, avec l'accord de
  l'utilisateur** : écran titre à 38 s (48 s avec nro-e15), liste relue en 0,46 s, 0 FATAL, 0 variante, sauvegarde et réglages inchangés ; nro-e15 gardé dans `version-nro-e15/`. Leçon : comparer la durée du démarrage avec la version d'avant, pas seulement regarder qu'il démarre.
- **Étape 9, version instrumentée prête le 2027-01-01** (out/copies/nro-pgo1 sur incus, renut.nro ef1c28ca ; code de nro-e16 ; dossier app/out/switch-pgo-gen,
  `-DBANJO_PGO=generate -DBANJO_SWITCH_LTO=ON -DBANJO_RENUT_RELEASE_SHADERS=ON`, 15 min). Les réglages de compilation sont ceux de nro-e16, à ces deux-là près. Émulateur : missions 1 et 2, 0 FATAL,
  relevé écrit toutes les 2 min (`pgo/banjo_pgo_<N>.stream`, 6 Mo). Fusion : `tools/linux/pgo_fusion.sh` (610 fichiers sur 610, 1 249 copies sur 1 249 dans leur morceau). **Ne rien régénérer, ni reprendre la base,
  ni modifier app/ ou sdk/ avant d'avoir fait la version finale** : une fonction changée perd son relevé. Le profil reste dans out/ (tiré du jeu) ; `pgo-inplace/` est celui de la base (Katamari), à
  ne pas utiliser. Chaîne entière essayée avec le relevé de l'émulateur : version finale d'essai (app/out/switch-release, 12 min ; out/copies/nro-pgo1-essai-emu) ; sur 7 fichiers
  (rendu, jeu, copies : 3 855 fonctions), aucune sans relevé (`tools/pgo_profile_check.py`, à lancer dans le conteneur). Missions 1 et 2 avec elle : 0 FATAL, images bonnes.
  **Installée sur la Lite le 2027-01-01 à 15 h 39, avec l'accord de l'utilisateur**, le temps d'une partie : écran titre à 39 s, 0 FATAL, relevé écrit à 2 min en moins de 3 s, sans saccade, relu en entier (610 sur 610).
  **HOME n'écrit rien** : `SuspendHomeSleepNotify` (windowed_app_context_switch.cpp) endort le programme avant `OnWindowFocusChanged(false)`, et le fermer depuis l'accueil ne passe pas par `OnShutdown`, contrairement à ce
  que dit banjo_pgo.cpp (à signaler à la base) ; les 2 dernières minutes d'une partie sont donc perdues. `banjo_pgo_1.stream` est notre essai : ne pas le fusionner avec la partie.
- **Étape 9, partie de collecte de l'utilisateur, 2027-01-01, 16 h 29 à 17 h 07** (nro-pgo1, 37 min dont 30 en combat ; copies : out/lite/partie-pgo-20270101, rien effacé sur la carte) :
  0 FATAL, 0 erreur, 14 variantes compilées pendant le jeu. Relevé `banjo_pgo_2.stream` (4da3410d, 7,1 Mo) : 610 fichiers sur 610, 1 249 copies dans leur morceau ; profil dans
  out/maj/profil-partie-20270101 (incus). Recueil complété : 387 -> 431 pipelines.
- **nro-e17 = version finale LTO + PGO** (out/lite/nro-e17 ici, out/copies/nro-e17 sur incus ; renut.nro 35c71a41 ; code de nro-e16, recueil complété). 3 855 fonctions contrôlées sur 7 fichiers, aucune sans
  relevé. **Mesure sur la Lite** (mission 1 rejouée par images, essai-ult/, deux parties de nro-e16, trois de la version finale, `mes-pgo.sh` puis `comparer_fils.py` de out/lite : temps ramené au même nombre de dessins) :

  | à 400 dessins par image | nro-e16 | nro-e17 | écart |
  |---|---|---|---|
  | fil de dessin du jeu | 6,16 ms | 5,45 ms | -12 % |
  | tous les fils | 19,47 ms | 17,40 ms | -11 % |

  Les deux parties de nro-e16 s'accordent à 1 %, les trois de la version finale à 5 %. Les deux premières ont été jouées avec le même code et l'ancien recueil, la troisième avec le fichier définitif :
  431 pipelines sur 431 préparés en 2,1 s, 0 FATAL, 0 erreur, aucune variante compilée pendant le jeu. Émulateur, missions 1 et 2 avec le fichier définitif : 0 FATAL, 57 et 55 captures, images bonnes. Images/s identiques (59,6) : cette scène tenait déjà 60 ; le gain est de la marge pour les scènes plus chargées.
- **Pièges de cette compilation** : `JOBS=16` fait compiler ensemble 10 morceaux de copies en masse à 2,3 Go chacun (mémoire d'incus pleine) : **JOBS=6** en repartant de zéro ;
  `-DBANJO_SWITCH_LTO_JOBS=8` est sans danger (édition des liens en 3 min 30, 21 Go libres au moins). **Ne rien pousser pendant une compilation** : od_recueil.inc envoyé pendant celle-ci avait une date plus ancienne que son objet, ninja
  l'a cru à jour et le premier fichier contenait l'ancien recueil (vu sur la Lite : « 387 pipelines sur 387 ») ; effacer l'objet, puis chercher les octets du recueil dans le .nro.
- **Après `codegen.sh` pour une seule accroche** (sub_823A0400) : remettre une date ancienne aux fichiers générés identiques évite de tout recompiler pour la Switch (25 unités),
  mais casse l'en-tête précompilé de la version PC (`renut_pch.h has been modified`) : effacer `cmake_pch.hxx.pch` de renut_recomp et tout recompiler.

#### Release 1.1.0 préparée le 2027-01-01 (rien poussé, rien publié)

- **nro-e17 installé sur la Lite le 2027-01-01 à 17 h 48, accord de l'utilisateur** : relu après l'envoi (35c71a41), lancé par le raccourci, 673 pipelines sur 673, quatre cœurs, 0 FATAL, 0 erreur ;
  sauvegarde et réglages intacts. nro-pgo1 dans `version-nro-pgo1/`. Pas encore joué par l'utilisateur.
- **Première installation comme un joueur, Lite** (dossier à part essai-e17-zero, laissé sur la carte) : 5 301 fichiers contrôlés en 89 s, 0 mauvais ; recherche 12,9 s, traduction 71,1 s, compilation
  262,8 s, 431 pipelines en 24,4 s : 7 min 43 en tout, écran titre ensuite, 0 FATAL. La ligne d'erreur « no GLSL package » du premier lancement est normale (shaders pas encore préparés).
- **Émulateur** : mise à jour depuis la 1.0.0 (201 shaders préparés, 0 traduit en jeu, 0 FATAL) ; installation de zéro puis mission 1 (37 captures bonnes, 0 FATAL).
- **Menu de réglages de la base** (A+B+X+Y+L+R) ouvert pour la première fois sur la Lite : s'affiche bien, suit la langue de la console, rien de Katamari dans les onglets vus (Graphismes, Commandes,
  Système ; Succès pas regardé). Aucun réglage changé pendant l'essai : l'écriture dans opdarkness.toml est lue dans le code, pas essayée.
- **Fichiers** : `tools/linux/paquet_release.sh <renut.nro> <renut_unpacked.nro>` -> dist/operation-darkness-nx-1.1.0.zip (non versionné) ; annonce dist/release-1.1.0.md ;
  `tools/linux/depot_public.sh` -> arbre du dépôt public, sans pgo-inplace/, natives/, app/icon/, app/.github/ ni dist/.

## Annexe : passes GLSL à porter en C++ (étape 6)

Mesuré sur le GLSL issu de DXC ; à refaire sur celui de glslang, qui peut différer.

- Déjà en C++ chez nous (6) : alpha, earlyz, vsout, pred, sel, ifmerge.
- Déjà en C++ dans ds2-nx, `app/src/shader_install/ds2_glsl_passes.cpp` (9 utiles ici) : vszero, pszero, bool01, alphamask,
  dowhile, selsame, deadcomp, guardsel, earlykill. À comparer avec la version actuelle de la base (elles datent de novembre).
- À écrire (26) : clipspec, vsepi, invariant, fltneg, tess, switchif, vfetch, expfmt, expflat, expparts, scalecodes,
  plainfetch, fetchconv, onex, fetchendian, rawvin, sext, bonerow, clamp7e3, nan7e3, pwl_exact, vskill, clampcensus,
  preshader, selarm, logclamp.
- glslang : les 2 shaders refusés utilisent `RENUT_CUBE_GET(j)` de shader_common.h (`j##u`) ; écrire le littéral dans la
  préparation. La chaîne compile avec l'entrée `main`, `BANJO_DEKO3D=1`, `RENUT_RECOMP=1`, Vulkan 1.0.
- `deko3d_glsl.py` de la base a 530 lignes contre 421 pour la version d'où vient notre `od_deko3d_glsl.cpp` : écart à porter
  avant les passes.

Les résultats bruts de l'inventaire (adresses Direct3D trouvées, natifs reconnus, scripts) sont dans
`out/inventaire-20261230/` de ce dossier, non versionnés.
