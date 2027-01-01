// opdarkness - images du jeu (appels de D3DDevice_Swap) et captures à une image exacte (od_images.cpp).
#pragma once

#include <cstdint>

namespace opdarkness {

// Nombre d'images présentées par le jeu depuis le démarrage (le compteur de la base, g_banjo_game_frames).
uint64_t ImagesPresentees();

// Appelée au début de chaque D3DDevice_Swap, son numéro compté (gpu/d3d/hooks/device.cpp).
void AuSwap(uint64_t image);

}  // namespace opdarkness
