// opdarkness - les shaders du jeu faits par la console elle-même, vus du jeu (docs/ultimate-rebase-plan.md, étape 6) :
//   1. AvantLeMoteur : le paquet d'une partie d'avant complété des shaders que le jeu y a compilés (shader_capture/), avant que le moteur
//      ne le lise ; une à deux secondes, seulement s'il y en a de nouveaux ;
//   2. Installer : sans paquet valable, celui-ci fait depuis les fichiers du joueur, derrière l'écran de démarrage, puis lu par le moteur ;
//      et la variante passe-partout de chaque shader compilée par uam, celle qu'un dessin prend pendant que la sienne se fait ;
//   3. en partie, un shader absent du paquet est traduit sur un fil de fond : un filet, les 201 des fichiers sont tous installés d'avance.
// Switch seulement : la version PC garde ses shaders SPIR-V compilés dans l'exécutable.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>

namespace rex::ui {
class ImGuiDrawer;
}

namespace opdarkness::shaders_console {

void AvantLeMoteur();

// Le jeu chargé et pas encore lancé ; `image` : default.xex en mémoire.
void Installer(const uint8_t* image, size_t taille_image, const std::filesystem::path& racine, rex::ui::ImGuiDrawer* imgui,
               const std::function<void()>& presenter);

}  // namespace opdarkness::shaders_console
