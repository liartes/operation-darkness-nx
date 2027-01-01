# Operation Darkness : position par rapport à la base

- Base : renut_nx_ultimate_base, commit `d3cc119d83bf54009da89477598cd8d5110d3893` (2026-12-31, ports 2256 et 2257).
- La branche `ultimate` part de l'arbre entier de `4ed568fb360ece4a7da2c2d08274f2d497a26838` (2026-12-29 ; premier commit, arbre
  identique) ; `76053388` puis `172efc30` fusionnés le 2026-12-30, `d3cc119d` le 2026-12-31 (`git cherry-pick --no-commit` de chaque commit de la base).
- Rebase en cours : voir [ultimate-rebase-plan.md](ultimate-rebase-plan.md).

## Écarts avec la base

### Corrections utiles à la base (à lui signaler à l'étape 10)

| Fichier | Écart | Raison |
|---|---|---|
| sdk/include/rex/chrono/chrono.h | libstdc++ reconnue par sa version (`_GLIBCXX_RELEASE < 13`) et non par `__cpp_lib_chrono` | GCC 13 (Ubuntu 24.04) a déjà `clock_time_conversion` et `clock_cast` sans annoncer la macro : définis deux fois, rien ne compilait sous Linux |
| sdk/include/rex/ppc/context.h (`REX_FPU_CENSUS_CLEAN`) | drapeaux du processeur effacés sur tout x86, et aussi dans `restoreGuestBits` | recensement CG-13 faux (100 % des zones comptées) : un fil neuf hérite des drapeaux levés par l'autotest du démarrage, un rappel du jeu rend ceux de l'hôte, et les fichiers du SDK, compilés sans `REX_DIET_CENSUS_ON`, ne les effaçaient pas. Prouvé par un programme isolé (0 zone comptée après correction, 100 sur 100 avant) |
| tools/late_forms.py, app/CMakeLists.txt (`RENUT_STACK_ALIGN_16`, OFF) | pile du jeu supposée alignée sur 8 et non 16 | le décodeur WMV du XDK (2.0.6534 ; 828FE134 et 828FE500 ici) appelle son lecteur entre `addi r1,r1,-72` et `addi r1,r1,72` : tout ce qui lit une vidéo a une pile alignée sur 8, et la version Switch dit le contraire au compilateur (`__builtin_unreachable`). Vu par `RENUT_LATE_FORMS_CHECK` pendant la vidéo d'introduction ; concerne tout jeu qui a ce décodeur |
| sdk/src/system/xmemory.cpp | numéro du processus dans le nom de la mémoire partagée (Linux) | deux jeux lancés au même instant partageaient leur mémoire (nom = l'heure seule, `shm_open` sans `O_EXCL`) et s'arrêtaient en sautant à une fonction de l'autre ; reproduit en forçant le même nom |
| tools/fill_notes.py (nouveau), tools/post_codegen.py | les remplissages en masse des copies (idée 2020 de tools/batch9/z.py) annoncés à la garde (`s.Note`) | la garde (`banjo_cpu_verify`, `banjo_hot_guard_*`) ne pouvait pas remettre la mémoire effacée par la passe d'essai : l'appel réel partait d'une mémoire déjà à zéro. Ici 8232AFA8 arrêtait le jeu au démarrage sous la garde (« invalid function at 0x00000000 ») ; 164 remplissages dans 142 copies. Rien ne change hors de la garde ni sur la Switch ; test : tools/tests/fill_notes_test.py. Éteindre : `RENUT_FILL_NOTES=0` |
| tools/batch9/rn.py, tools/batch9/cb.py (`REX_PICK`, Switch seulement) | (1) `%x4` au lieu de `%4` : une constante 0 donnait `csel x3,x3,0,ne`, refusé par l'assembleur ; (2) l'idée 5461 (macros des cartes) ne touche plus la ligne de `REX_PICK`, qui a aussi un paramètre `a` : sa conversion en 64 bits partait, et `csel` lit 64 bits | (1) arrêtait la compilation de nos copies ; (2) **sans aucune erreur visible** : 63 emplois sur 91 y passent une valeur de 32 bits, moitié haute du registre indéfinie. Le contrôle sur PC ne le voit pas (autre forme). Test : tools/tests/rex_pick_test.py, qui assemble la macro s'il trouve un g++ AArch64 |
| tools/tests/hidden_args_test.py | un pointeur de l'appelant transmis avec un registre déplacé d'autant (`r31 = r3 + 4 ; r3 = r31 ; f(r3)`) n'est plus compté comme mal placé ; un déplacement absent ou différent l'est toujours (cas inventés ajoutés) | fausse alerte sur 822E5480 -> 8260C070 (copies 822F5670 et 822F5E00) : le mot 8 de l'appelé est bien le mot 12 de l'appelant |
| tools/batch9/{p,l,z}.py (idées 530, 3505, 2030 ; Switch seulement) | les trois routines d'appel qui prennent le contexte dans `x27` (`rex_call_target_kept`, `RexKeptCall`, `RexQuietTrap`) seulement avec `RENUT_FIXED_CTX` ; sans lui, la forme ordinaire déjà prévue | la version avec garde (`tools/build_switch_guard.bat`, `RENUT_FIXED_CTX=OFF`) s'arrêtait au démarrage : accès mémoire interdit dans la première fonction appelée ainsi (82576FA8), copies éteintes ou non |
| app/src/cpu/banjo_codegen_checks.cpp (`CensusImageBase`), tools/census_sites.py | adresse de base du programme aussi sous Linux ; `llvm-symbolizer-20` reconnu | les listes d'adresses des recensements donnaient des adresses d'exécution qu'aucun outil ne pouvait nommer |
| app/src/renut_engine/gpu/banjo_renut_deko3d.cpp (`Open`) | un deko3d_glsl.bin de version 1 posé à côté du .nro n'est lu que si le .nro a la table des shaders (`g_shaderCacheEntryCount != 0`) | laissé par une version plus ancienne, il faisait répondre oui à `PackageAvailable` : préparation des shaders sautée (2026-12-31) |

### Propre à Operation Darkness

| Fichier | Écart |
|---|---|
| app/renut_config.toml (`jump_pair_by_shape = false`) | port 2235 : le générateur trouverait seul setjmp (826A6360) et longjmp (826A5E10) ; déclarés, la vidéo d'introduction sort brouillée |
| tools/tests/short_state_test.py | connaît `AlphaTestAtTheEnds`, notre ajout de draw.cpp |
| tools/linux/ | compilation, génération, essais sous Linux (la base n'a que des .bat et .ps1) ; tools/switch/icone.py |
| tools/linux/nro_final.py | dernière étape de build_switch.sh : dossier personnel retiré du .nro, **puis** compression du port 2257, hors du conteneur (il n'a pas zstd) ; dans la compilation, la compression passerait avant le nettoyage. ryujinx.sh prend renut_unpacked.nro |
| tools/linux/options_cmake.py | réglages de compilation restés à l'ancien défaut de la base dans CMakeCache.txt ; à lancer après chaque reprise |
| tools/od_liste_copies.py, app/src/cpu/hot/localized_bulk.txt, app/indirect_{promotions,no_cache,busy}.txt | nos listes : 1 249 copies (quatre parties de la 1.0.0 sur la console), appels indirects (recensements PC des missions 1 et 3) |
| app/opdarkness_switch_defaults.toml, app/opdarkness_switch.toml | remplacent katamari_switch*.toml ; chaque réglage y a sa raison |
| app/CMakeLists.txt | nom, auteur, version (1.1.0), icône (jaquette non versionnée, faite par build_switch.sh), nom du .nro pour l'émulateur, `opdarkness.toml` donné aussi à `rexglue_switch_startup` (`REX_SWITCH_TOML_NAME`, `REX_SWITCH_CONFIG_NAME` : deux clés lues avant les autres) ; `katamari_wmv_ffmpeg.cpp` et `katamari_stage_diag.cpp` hors de la compilation |
| app/src/renut_app.h, app/src/katamari_builtin_config.h.in | `opdarkness.toml` ; diagnostic de Katamari retiré |
| app/src/cpu/hot/{hand,localized}.txt, app/busy_calls.txt, app/config/{hot_edges,hot_functions}.txt | vidés (listes de Katamari) ; les nôtres à l'étape 7 |
| app/src/renut_engine/gpu/d3d/, gpu/guest/vblank.cpp | adresses de nos fonctions Direct3D (XDK 2.0.6534 ; 330 accroches), positions du device et données du jeu, remplacées par `tools/opdarkness_d3d_remap.py` à partir de `tools/opdarkness_d3d_map.txt` et `tools/opdarkness_d3d_offsets.txt` (une preuve par ligne). **Après chaque reprise de la base : relancer l'outil** ; il s'arrête sur une accroche ou une position nouvelle. En plus, à la main : accroche de `D3DDevice_SetVerticalBlankCallback` (8234AC90 : la lecture de la manette à 60 Hz en dépend) et deux fonctions importées (8239A638, 82150228) |
| tools/linux/run_pc.sh | équivalent de tools/run_pc.ps1 |
| app/src/opdarkness/od_sommeil.cpp | Sleep(0) du moteur par site d'appel (greffe de la 1.0.0) : sans elle 4 à 11 images/s sur PC, 60 avec. Le `Sleep(0)` de la base dort 100 µs pour un fil de basse priorité. Avant de céder, publie les dessins retenus et exécute les rappels du GPU, comme l'attente de la base |
| app/src/opdarkness/od_lecture.cpp | fin de lecture sans tampon (greffe de la 1.0.0) : traitement sauté et relevé au journal |
| app/src/opdarkness/od_audio.cpp | rendez-vous des fils de mixage (82890C30) : dormir au lieu de tourner (29,1 -> 16,7 % d'un cœur sur la console), tous ces fils sur le cœur du système. La base a un natif du même code (Barrier, PGR4), qui tourne |
| app/src/opdarkness/od_compresseur.cpp | compresseur audio du moteur (82335928) : log10 et pow seulement au-dessus du seuil. La base allège ainsi le limiteur de XAudio, pas cette fonction |
| app/src/opdarkness/od_comptes.cpp | comptes de références du moteur (8232CEC0, 8232CF90), par les exports bruts du SDK de la base |
| app/src/opdarkness/od_matrices.cpp | produit de matrices 4x4 du moteur (82609660, 82609788) |
| app/src/opdarkness/od_chrono.cpp | relevés d'heure des statistiques du moteur (82576F40) à 0 : personne ne les lit |
| app/src/opdarkness/od_fil_maj.cpp | mise à jour des scènes sur un second fil (822EEE10) ; alternance `banjo_renut_ab_target = 100019` (numéros d'un portage : à partir de 100000) |
| app/src/opdarkness/od_boost_chargement.cpp, od_chargement.h | chargements reconnus au fil de lecture du moteur : processeur accéléré |
| app/src/opdarkness/od_enregistreur.cpp, tools/linux/entrees_script.py | essais : manette enregistrée et rejouée (82399730, 82399808), repérée par lectures, images ou temps |
| app/src/opdarkness/od_images.cpp, od_images.h ; une ligne dans gpu/d3d/hooks/device.cpp | essais : captures à des images exactes (`od_captures_images`) |
| app/src/renut_engine/gpu/guest/vblank.cpp | essais : `od_vblank_par_image`, une vblank par image du jeu ; éteinte |
| app/src/renut_engine/gpu/render/draw.cpp | `AlphaTestAtTheEnds` (`od_test_alpha_tolerant`) : tests alpha « égal » et « différent » à 0 ou 1 faits à un demi-pas de 8 bits. `RENUT_ALPHA_TEST_UNORM8` de la base toucherait tous les tests |
| tools/opdarkness_shader_edits.py, app/src/renut_engine/gpu/gpu.cmake | flou de profondeur et ombres portées allégés, entre les deux passages de XenosRecomp (`OPDARKNESS_FLOU`, `OPDARKNESS_OMBRES`) |
| app/src/renut_app.h (OnConfigurePaths) | sauvegardes et cache dans `opdarkness/`, le dossier de la 1.0.0 : le SDK prend le nom du programme (`renut`) |
| app/src/renut_engine/gpu/backend/queued.cpp (`PutRecord`, Switch) | dernier morceau du device de 8 octets (la version NEON demandait des multiples de 16 : arrêt à la compilation) ; **à signaler à la base** |
| sdk/src/core/threading_posix.cpp | `LockTakenInTime` (Switch) : 2 ms au moins pour prendre le verrou, même pour une attente à délai nul ; **à signaler à la base** |
| sdk/src/ui/switch_apm.cpp | `RexSwitchApmCpuBoost(0)` remet la vitesse normale, comme son en-tête le dit (la fonction ignorait 0 : après notre premier chargement, le GPU restait à 76,8 MHz) ; le mode accéléré attend la fin du contrôle des 460 MHz (`g_checking`) : lancé pendant l'installation des shaders, ce contrôle lisait 76,8 MHz et laissait 307 MHz pour toute la première partie ; **les deux à signaler à la base** |
| app/thirdparty/plume/plume_deko3d{.h,.cpp,_commands.cpp}, banjo_renut_deko3d.cpp | `DK_CULL_PLANES` (`od_ombres_triangles`) : un pipeline dont les deux shaders portent cette marque fait écarter par le GPU les triangles entièrement hors d'un des plans 1 à 5 (SET_USER_CLIP_OP = CULL, sans découpe). Éteindre la clé dans un émulateur qui découperait |
| tools/opdarkness_shader_edits.py --glsl, tools/linux/switch_shaders.sh | ombres portées : vraie sortie après le rejet (`discard; return;` : uam ne met pas de branchement après un discard) et distances aux plans dans les deux shaders de sommets |
| app/opdarkness_switch_defaults.toml | `asura_renut_scale_without_composite_list = true` : sans liste de shaders de composition, la définition dynamique de la base n'agit pas |
| app/src/opdarkness/od_fichiers.{h,cpp}, od_fichiers_liste.inc, od_ecran.{h,cpp}, od_demarrage.{h,cpp}, tools/opdarkness_file_list.py | démarrage repris de ds2-nx : fichiers du jeu regardés à chaque lancement et comparés à ceux du disque au premier (`od_verify_files`), variantes de shaders de la liste préparées avant le jeu (`od_precompile_variants`), derrière un écran avec barre, remerciements, mention d'indépendance et version |
| app/src/renut_app.h (OnFinalizePaths, OnPostLoadXexImage), gpu/overlay/app_integration.{h,cpp} (`PresentOverlayNow`), gpu/render/pipeline.cpp (`PrecompileListedPipelines`) | accroches de ce démarrage. Le contrôle est dans OnFinalizePaths (dans OnConfigurePaths chez ds2-nx) : le dossier donné par `opdarkness.toml` n'est connu que là |
| app/src/opdarkness/shaders/, app/cmake/od_shader_chain.cmake, tools/od_chaine_verif.py | **shaders faits par la console** (étape 6) : conteneurs cherchés dans default.xex et les .igb, XenosRecomp de la base, glslang, SPIRV-Tools, SPIRV-Cross, puis `tools/deko3d_glsl.py` et 39 passes de `tools/deko3d_glsl_opt.py` en C++. **Après chaque reprise de la base** qui touche XenosRecomp, ces deux scripts ou `shader_common.h` : relancer `od_chaine_deko3d` et `od_chaine_verif.py` (0 écart attendu), porter la différence, changer `od_marque.h` |
| app/src/renut_engine/gpu/banjo_renut_deko3d.{h,cpp} | paquet installé : notre marque (`od_marque.h`) à la place de celle de l'installateur en ligne ; `ReloadInstalledPackage`, `AddRuntimeGlsl`, `PrepareDefaultVariant` |
| app/src/renut_engine/gpu/render/shader_library.{h,cpp}, d3d/hooks/shader.cpp | table des shaders refaite après l'installation (`ReloadShaderTable`) ; shaders absents du paquet vus en partie, ajoutés quand leur traduction finit (`SetMissingShaderHandler`, `AddRuntimeShaderEntry`, `RuntimeShaderReady`) |
| app/src/renut_engine/gpu/render/pipeline.cpp (`AddReleaseList`, `OD_RECUEIL`), app/src/opdarkness/shaders/od_recueil.*, tools/opdarkness_recueil.py | **recueil des pipelines** des parties déjà jouées, intégré au .nro (demande de l'utilisateur, idée de ds2-nx) : lu quand il n'y a pas de pipeline_list_release.bin à côté ; à refaire quand la base change `kListVersion` ; une liste de version 4 ou moins (la 1.0.0) est ignorée au lieu d'être convertie (`LoadList`) |
| app/src/opdarkness/od_boutons*.{h,cpp}, app/src/renut_app.h (`AvantLeMoteur(defaults.game_data_root)`), app/CMakeLists.txt | **images de boutons de la Switch** (demande de l'utilisateur, d'après ds2-nx ; docs/opdarkness-boutons.md) : planche servie par `SetHostFileOverride`, pages du tutoriel retouchées dans l'accroche de sub_823A0400 (décodeur PTC du jeu) ; écran titre et phrases refaits aussi ; `od_button_icons` |
| sdk/include/rex/filesystem/devices/host_path_entry.h, sdk/src/filesystem/devices/host_path_{entry,index}.cpp | **défaut de la base, à signaler** : avec `SetHostFileOverride`, la liste des fichiers gardée n'était jamais réutilisée (9,4 s de plus à chaque démarrage sur la Lite) ; `disk_name()` garde le nom du fichier sur la carte |
| tools/pgo_profile_check.py | marche aussi sous Linux (chemin de gcc-nm, commande lancée par le shell) ; à proposer à la base |
| app/cmake/banjo_renut_gpu.cmake | `BANJO_RENUT_RELEASE_SHADERS=ON` : table vide (od_table_vide.cpp) et aucun paquet dans le .nro, rien qui vienne du jeu |
| sdk/thirdparty/CMakeLists.txt, glslang/.../ossource.cpp | `REXGLUE_GLSLANG_HLSL` (coupée par défaut) ; verrou de glslang tenu par un seul fil |

Retirés : `dist/switch/`, `pgo/` (profil de Katamari), `banjo_hot_opt.inc`, `prefetch_ab.txt`, `prefetch_ahead.txt`,
`silent_stores.txt`, `katamari_stage_diag.cpp`, `make_katamari_tomls.py`, `katamari_files.py`, `katamari_shader_files.py`,
l'icône de Katamari.

Gardés exprès malgré leur nom :

- `app/src/katamari_keys.cpp` : du code commun (limiteur d'images, clés lues par le reste). L'outil de synchronisation de la
  base le reprend à ce chemin ; le plan le listait à tort parmi les fichiers à retirer.
- `app/src/cpu/katamari_wmv_ffmpeg.cpp` (non compilé) : modèle pour nos vidéos WMV.
- `tools/renut_hook_map_katamari.txt`, `renut_hook_remap_katamari.py`, `renut_device_offsets_katamari.py` : modèles pour
  l'étape 3, à retirer ensuite.
- Les noms de mécanisme (`KATAMARI_BUILTIN_CONFIG`, `KATAMARI_RENUT_HOOKS`, `RENUT_KATAMARI_SDK_NATIVES`) et le nom interne
  `renut` : communs à tous les portages.
- `app/renut_config.toml`, `app/overrides.toml`, `app/config/renut_funcs.toml` : encore ceux de Katamari, remplacés à l'étape 2.

## Tests de la base sous Linux (2026-12-30, ryzen, 491 tests Python)

Mêmes tests sur la base intacte et sur notre arbre. 92 échouent des deux côtés, presque tous pour l'environnement (chemins
`C:/devkitPro`, `numpy` et `zstandard` absents). Différences :

- réussis chez nous seulement : `log_statement`, `rumble_menu` (correction de chrono.h) ; `state_object_row` (trop long au
  premier passage dans la base) ;
- échouent chez nous seulement : `declined_body`, `port_natives`, `switch_hot_bulk_pgo` (lisent les listes de Katamari,
  vides) . `dead_way` échouait par
  une fausse alerte de l'outil, corrigée dans la base 76053388 : réussi depuis.

Les réglages du rendu sont ceux de la base (sans fil de rendu, relais des couleurs, dessin rapide) : décision de l'utilisateur
du 2026-12-30. Les tests du mode direct ont besoin de clang++ dans le PATH.
