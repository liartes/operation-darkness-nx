// opdarkness - l'écran du démarrage : ce que la console fait avant le jeu (contrôle des fichiers, préparation des shaders ; à l'étape 6 leur
// traduction), une barre, le temps restant, les remerciements, ce que ce portage n'est pas, son nom et sa version.
// Repris de ds2-nx (app/src/shader_install/ds2_install.cpp, « Ecran » et BehindTheScreen, 2026-12-04) le 2026-12-30.
#pragma once

#include <functional>

namespace rex::ui {
class ImGuiDrawer;
}

namespace opdarkness::ecran {

// Dit où en est le travail : pour mille, et le texte de l'étape (nullptr : le même).
using Progres = std::function<void(int pour_mille, const char* etape)>;

// 'travail' sur un fil à lui ; le fil appelant (celui de l'interface) dessine l'écran pendant ce temps, avec 'presenter'
// (renut::gpu::PresentOverlayNow) toutes les 33 ms. L'écran n'apparaît qu'après 'attente_ms' : un travail plus court ne montre rien.
// 'imgui' nul : le travail seul. 'titre' et 'detail' en anglais : le joueur les lit.
void Derriere(const char* titre, const char* detail, const std::function<void(const Progres&)>& travail, rex::ui::ImGuiDrawer* imgui,
              const std::function<void()>& presenter, int attente_ms = 0);

}  // namespace opdarkness::ecran
