// opdarkness - ce qui se fait avant le jeu, sur le modèle du démarrage de ds2-nx (2026-12-30) : ses fichiers regardés à chaque lancement et
// comparés à ceux du disque au premier (od_fichiers.h), les variantes de shaders déjà rencontrées préparées, derrière l'écran d'od_ecran.h.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>

namespace rex::ui {
class ImGuiDrawer;
}

namespace opdarkness::demarrage {

// OnFinalizePaths, avant le rendu, quand le dossier donné par le toml est connu. false : ce qui manque a été dit au joueur, le jeu ne peut pas démarrer (PC : toujours true).
bool FichiersEnPlace(const std::filesystem::path& racine);

// Juste après, avant le rendu et avant que les fichiers du jeu soient montés : les images de boutons (od_boutons.h) et ce que le rendu lira en
// démarrant (le paquet de shaders fait par la console).
void AvantLeMoteur(const std::filesystem::path& racine);

// OnPostLoadXexImage, sur le fil de l'interface. `image` : default.xex en mémoire. 'imgui' nul : sans écran (autre rendu que reNut).
void AvantLeJeu(const uint8_t* image, size_t taille_image, const std::filesystem::path& racine, rex::ui::ImGuiDrawer* imgui, const std::function<void()>& presenter);

}  // namespace opdarkness::demarrage
