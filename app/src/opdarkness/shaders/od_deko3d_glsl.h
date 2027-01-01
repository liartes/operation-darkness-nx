// opdarkness - GLSL Vulkan de SPIRV-Cross -> GLSL qu'uam accepte, pour les shaders du jeu traduits par la console
// (docs/ultimate-rebase-plan.md, étape 6). Portage à l'identique de tools/deko3d_glsl.py (la base ; le script dit pourquoi
// chaque transformation) dans le cas des shaders du jeu : --ubo-map 5:0,6:1,7:2 et --sampler-words handle. Vérifié contre le
// script sur la sortie de l'outil PC od_chaine_deko3d (tools/od_chaine_verif.py). Laissé : les images de stockage et les textures à
// plusieurs échantillons liées, qui ne servent qu'aux shaders du portage.
#pragma once

#include <string>
#include <string_view>

namespace opdarkness::deko3d_glsl {

// La sortie de SPIRV-Cross avec les noms et l'écriture des nombres du SPIR-V de DXC (in_var_TEXCOORD0, g_UboShared, .v[34u],
// << 8u), ceux que tools/deko3d_glsl.py et les passes de tools/deko3d_glsl_opt.py cherchent : ainsi ils s'appliquent tels quels au
// texte que rend glslang.
std::string NomsDeDxc(std::string_view vk);

// `vk` : sortie de SPIRV-Cross (--version 460 --vulkan-semantics --relax-nan-checks). Rend false avec la raison dans
// `erreur` quand le shader a ce que la conversion ne sait pas traiter (exception Unsupported du script).
bool Convertir(std::string_view vk, bool vertex, std::string& sortie, std::string& erreur);

}  // namespace opdarkness::deko3d_glsl
