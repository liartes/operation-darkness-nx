// opdarkness - la traduction des shaders du jeu pour deko3d par la console elle-même, sans DXC :
//   conteneur Xenos -> XenosRecomp de la base (HLSL) -> allègements du jeu (od_retouches) -> préparation pour glslang
//   (od_prep_glslang) -> glslang (HLSL -> SPIR-V) -> légalisation et passes de performance de SPIRV-Tools -> SPIRV-Cross (GLSL Vulkan),
//   remis dans la forme de DXC -> conversion pour uam (od_deko3d_glsl) -> passes de la base (od_passes_glsl) -> allègements du jeu ->
//   uam (DKSH, facultatif).
// L'outil PC od_chaine_deko3d fait la même chose et écrit chaque étape ; tools/od_chaine_verif.py la compare aux scripts de la base.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "od_xenosrecomp_renut.h"

namespace opdarkness::chaine_deko3d {

struct Resultat {
  bool ok = false;
  std::string etape;   // celle qui a échoué (vide si ok)
  std::string erreur;
  xenosrecomp_renut::Shader shader;
  std::string hlsl_prepare;
  std::vector<uint32_t> spirv;  // après légalisation
  std::string glsl_vulkan;      // SPIRV-Cross
  std::string glsl;             // pour uam
  std::vector<uint8_t> dksh;
  // Durée de chaque étape en ms : XenosRecomp, préparation, glslang, légalisation, SPIRV-Cross, conversion, uam.
  double ms[7] = {};
};

// Un appel par shader ; glslang doit être initialisé (glslang::InitializeProcess). TraduireGlsl s'arrête au GLSL pour
// uam et peut tourner sur plusieurs fils à la fois ; CompilerDksh (uam) ne tourne que sur un fil, celui qui a fait
// uam::init(), à grande pile (8 Mo ; uam_api.h). Traduire fait les deux.
void TraduireGlsl(const uint8_t* conteneur, Resultat& r);
// Tout changement du texte rendu change aussi la marque du paquet (od_marque.h).

// glslang::InitializeProcess / FinalizeProcess (comptés par glslang), pour un fil qui traduit longtemps.
void InitialiserGlslang();
void LibererGlslang();
void CompilerDksh(Resultat& r);
void Traduire(const uint8_t* conteneur, bool avec_uam, Resultat& r);

struct Reglages;

// Jusqu'au GLSL, tous les conteneurs (gros-boutistes, tels que dans les fichiers) sur `reglages.fils` fils (placés et
// avec l'allocateur par fil selon les réglages) ; `resultats[i]` pour `conteneurs[i]`. glslang initialisé et libéré
// ici. `progression(fait, total)` après chaque shader, depuis les fils, un appel à la fois : la part du travail, pas un nombre de shaders.
void TraduireGlslTous(const std::vector<const uint8_t*>& conteneurs, std::vector<Resultat>& resultats,
                      const Reglages& reglages, const std::function<void(size_t, size_t)>& progression = {});

struct Reglages {
  bool uam = true;     // phase 2 : DKSH par uam
  bool boost = false;  // Switch : mode boost du processeur pendant l'essai
  int fils = 1;        // phase 1 : fils jusqu'au GLSL
  bool placer = false; // Switch : chaque fil sur son cœur (0, 1, 2 tour à tour ; uam sur coeur_uam)
  int coeur_uam = 2;
  bool allocateur_par_fil = false;  // Switch : rpmalloc dans les fils de la phase 1 (od_alloc_fils.h)
};

// Les conteneurs de tous les fichiers de `entree` (même recherche que XenosRecomp, sans doublons) : 1. traduits
// jusqu'au GLSL sur `fils` fils, 2. uam sur un fil ; les fichiers de chaque étape et rapport.txt (durée de chaque
// phase) dans `sortie`. glslang et uam initialisés et libérés ici. Rend le nombre de shaders menés au bout.
int Essai(const std::filesystem::path& entree, const std::filesystem::path& sortie, const Reglages& reglages);

}  // namespace opdarkness::chaine_deko3d
