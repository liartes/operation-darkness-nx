# Operation Darkness : formes de calcul non exactes, recensements et verdicts

Étape 7 du plan (docs/ultimate-rebase-plan.md), d'après docs/rebasing-a-port-prompt.md partie 6. Recensements sur PC (incus) le 2026-12-30,
rejeux par images : passage 1 = missions 1 et 3, 15 min chacune (programme sans copies) ; passage 2 = missions 1 et 2, 700 s au plus chacune
(sans copies, `RENUT_LATE_FORMS_CHECK=ON`). Journaux : out/recens1 et out/recens2 d'incus (non versionnés). 0 FATAL dans les quatre.
Le journal de la mission 1 du passage 1 a été écrasé par une relance (reste celui d'un arrêt au démarrage) : ses chiffres viennent du relevé fait avant.

| Objet | Relevé | Verdict |
|---|---|---|
| CG-13, mode unique (`BLUR_FPCR_ONE_MODE`, ON sur la Switch) | refait le 2026-12-31 au compteur corrigé, les trois missions sur le champ de bataille : 0 zone touchée par seconde presque tout le temps ; 0,7 % (103 sur 14 723, cinq par image) pendant le choix d'une cible en mission 3 ; 1 à 5 % pendant 10 à 20 s au démarrage et aux chargements. Détail plus bas | **gardé ON** |
| #1 NaN signalants aux copies de flottants | 0 dans les 4 le 30 ; **1,8 à 9,3 millions** par essai le 31 (écart non expliqué, la base a changé entre les deux) | déjà ON dans la base (`RENUT_SNAN_PASS`), et c'est la forme de la Xbox 360 : ces mots passent intacts |
| #2 NaN convertis en entier | 0 dans les 4 | laissé éteint (la base le déconseille) |
| #17 divisions par zéro, INT_MIN / -1 | 0 dans les 4, et 0 le 31 (mission 1 en combat ; 2 et 3 jusqu'au chargement) | **ON** sur la Switch (build_switch.sh) |
| #41 comparaisons avec un NaN | 0 dans les 4, et 0 le 31 (mission 1 en combat ; 2 et 3 jusqu'au chargement) | **ON** sur la Switch |
| #42 min / max vectoriels à voies différentes | mission 1 : 0 ; mission 2 : 543 212 sur 33,3 M ; mission 3 : 206 638 sur 45,3 M | **non** |
| #3 / #4 écritures et lectures du FPSCR | 36 et 36 au plus, aucun changement de mode | rien à faire |
| #5 comparaisons entières qui copient XER[SO] = 1 | 0 dans les 4, et 0 le 31 (mission 1 en combat ; 2 et 3 jusqu'au chargement) ; et par le code : aucune instruction à débordement (`addo`, `subfo`...), un seul `mtxer`, qui recharge un contexte | **ON** sur la Switch, exact ici |
| Opérations simples à entrée non simple (relaxed floats) | 0,11 à 0,15 % ; jusqu'à plus d'un ulp d'écart, aucun NaN ni infini | laissé éteint (peut changer l'image) |
| Dénormaux dans les copies de flottants (`REX_SSASR_PURE_FLUSH`) | 0,4 à 1,9 M par passage | **non** |
| Miroir de r1 | 1,0 à 1,3 milliard d'appels par passage, 0 différence | bon |
| Renvois de pile et relectures après appel | 21 à 36 M et 3,8 à 9,3 M par passage, 0 différence | bon |
| Garde de la structure du device | retirée après 32 regards, tout changement marqué | bon |
| Deltas du device vérifiés | 1 214 987 (mission 3), 762 861 (mission 1) et 819 430 (mission 2) dessins, 0 écart | bon |
| Son : canaux remplis | les six (FL FR C LFE RL RR) | mixage inchangé |
| `kernel_handle_lookup_striped` | jusqu'à 11 510 recherches par seconde, verrou pris jusqu'à 70 fois | **allumé dans la version Switch le 2026-12-31** : PC et émulateur (deux parties) en combat sur la mission 1, 0 erreur, verrou pris 0 fois au lieu de 8 par seconde ; gain attendu très petit |
| `kernel_critsec_direct_futex` (Switch) | 39 à 117 attentes par seconde au plus (seuil ~100) | limite : à trancher sur la console |
| `thread_mutant_acquire_fast`, `thread_event_pulse_exact` | 0 | éteints |
| Formes tardives : vecteurs de pile | 503 M et 229 M d'adresses, 3,0 M et 2,8 M de voies, 0 différence | bon |
| Formes tardives : zone des piles (`RENUT_STACK_RANGE`) | zone bonne, **alignement 16 faux** pendant les vidéos WMV | gardée avec `RENUT_STACK_ALIGN_16=OFF` (alignement 8) |

Les trois formes allumées le sont par `tools/linux/build_switch.sh` (`BLUR_NEAR_EXACT`, `BLUR_NX_ONLY`) ; `-DBLUR_NEAR_EXACT=OFF` les éteint.

## CG-13 : où sont les résultats touchés (2026-12-31)

Sites relevés (8 à 13 min par essai ; scripts dans out/copies d'incus : cg13c.sh, sites_nm.py), hors autotest du démarrage. Le premier essai des missions 2
et 3 s'arrêtait avant le combat ; le second (cg13c) va sur le champ de bataille : mission 2 jusqu'au menu système du premier tour, mission 3 jusqu'au choix
d'une cible. Aucun tir ni tour ennemi dans ces deux-là. Nombres : premier essai, sauf mention contraire.

| Fonction | Nombre (m1 / m2 / m3) | Ce que c'est |
|---|---|---|
| 824C8A88 | 5 092 / 5 336 / 5 321 | couleur ARGB / 255, alpha multiplié par un facteur presque nul ; le résultat va dans du code vectoriel, qui met déjà ces valeurs à zéro |
| 823310A0 | 0 / 0 / 3 234 | VmsSound.cpp du jeu : trois réels d'un vecteur de son 3D, lus dans un objet (sub_8216CBB8) et rangés dans un autre ; de vrais réels, pas des entiers |
| 821AB610 | 0 / 0 / 519 | zone suivie d'une addition vectorielle, qui met déjà ces valeurs à zéro |
| 8232A460 | 45 / 47 / 45 | non identifié, un par 10 s |
| 821B11E8 | 0 / 0 / 13 840 (second essai) | choix d'une cible, quatre par image : coordonnée d'écran moins 0,5 (821B12E0) ; presque nulle ou nulle, le résultat est le même (-0,5). Le compteur donne la zone, pas l'instruction : attribution probable |
| 821B4788 | 0 / 0 / 3 409 (second essai) | même écran, un par image : zone suivie d'une addition vectorielle (821B4804) ; valeur d'origine non identifiée |
| les autres | 5 au plus par fonction | isolés |

La 1.0.0 l'avait écarté pour 2 à 2,6 % des zones en combat, avec un autre compteur ; cet écart n'a pas été expliqué. À surveiller à l'essai sur la console.
