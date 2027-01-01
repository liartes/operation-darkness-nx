// opdarkness - les allègements de shaders propres au jeu, pour la traduction par la console : ceux de tools/opdarkness_shader_edits.py
// (qui dit ce que fait chacun et ce qu'il gagne), au même endroit de la chaîne :
//   - Hlsl : flou de profondeur de champ allégé, ombres portées arrêtées hors de la zone de la carte d'ombres ;
//   - Hlsl et Glsl : la réduction 4x4 de l'image en 4 lectures filtrées ;
//   - Glsl : après les passes, la sortie des deux shaders d'ombres à cet arrêt et les plans des triangles hors de la zone.
// Même texte que le script : l'étape « retouches » de tools/od_chaine_verif.py.
#pragma once

#include <string>

namespace opdarkness::retouches {

struct Reglages {
  int flou = 1;  // 0 : le flou du jeu ; 1 : allégé ; 2 : comparaison (moitié gauche du jeu, droite allégée)
  bool ombres = true;
  // Réduction 4x4 de l'image (PS E3871126342211F6) : 4 lectures filtrées au lieu de 16. Même image à 720 lignes, écarts dans les lointains
  // flous en dessous ; approuvé par l'utilisateur sur captures (2026-12-30).
  bool moyenne = true;
};

// Les réglages par défaut de Hlsl et Glsl, que l'outil PC change pour ses essais (avant tout fil de traduction).
Reglages& Courants();

enum Bilan { kRien, kFaite, kFormeInattendue };  // kFormeInattendue : le shader reste celui du jeu

// `nom` : vs_ ou ps_ et l'empreinte du conteneur en minuscules.
Bilan Hlsl(const std::string& nom, std::string& hlsl, const Reglages& reglages = Courants());
Bilan Glsl(const std::string& nom, std::string& glsl, const Reglages& reglages = Courants());

}  // namespace opdarkness::retouches
