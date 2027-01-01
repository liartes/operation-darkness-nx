// opdarkness - les images de boutons du jeu dans le style de la Switch (docs/opdarkness-boutons.md), idée et dessin de ds2-nx (2027-01-01).
#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include <rex/ppc.h>

namespace opdarkness::boutons {

// Avant que les fichiers du jeu soient montés : la planche des boutons, l'écran titre et les phrases qui nomment START ou BACK, refaits d'après les
// fichiers du joueur (une fois, puis gardés dans cache/) et servis à leur place. Au moindre doute, ceux du jeu restent. Rien avec
// od_button_icons = "xbox" (le défaut sur PC).
void Preparer(const std::filesystem::path& racine);

const std::vector<uint8_t>& Planche();  // la planche redessinée, pour les pages du tutoriel (od_boutons_pages.cpp) ; vide : rien à changer

#if !defined(__SWITCH__)
void ExtraireLesImages(const PPCContext& ctx, uint8_t* base);  // od_ptc_extraire (essais sur PC), depuis un fil du jeu
#endif

}  // namespace opdarkness::boutons
