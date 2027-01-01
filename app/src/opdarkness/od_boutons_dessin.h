// opdarkness - les images de boutons du jeu (une planche DXT5 de 128x128, 2D/ICON/m08_ico1000a.cel) redessinées dans le style de la
// Switch. Sans dépendance au moteur : se compile seul (tools/tests/od_boutons_essai.cpp). Voir docs/opdarkness-boutons.md.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace opdarkness::boutons {

// À changer dès que le dessin change : le fichier gardé dans cache/ est alors refait.
inline constexpr int kVersionDessin = 1, kVersionTitre = 1, kVersionPhrases = 1;

uint64_t Empreinte(std::span<const uint8_t> octets);  // FNV-1a 64

// `cel` : le fichier du jeu, changé sur place (même taille, seuls les blocs différents sont recompressés). `police` : un fichier TrueType.
// `par_position` : le bouton du bas agit comme A (input_xbox_layout) ; chaque place montre alors la lettre de la Switch.
// Rend le nombre de blocs changés ; 0 : pas la planche attendue ou police illisible, `cel` intact.
int Redessiner(std::vector<uint8_t>& cel, std::span<const uint8_t> police, bool par_position);

// `xzp` : XUI/sop_0002_000.xzp, l'écran titre : « Press START button » devient « Press + button », sur place. Rend le nombre d'images changées (5) ;
// 0 : pas le fichier attendu, intact.
int EcranTitre(std::vector<uint8_t>& xzp);

// `liste` : TEXT/List_2.bin, les phrases anglaises : « Press START » et « Press BACK » nomment le + et le -, sur place. Rend le nombre de phrases changées.
int Phrases(std::vector<uint8_t>& liste);

// Les pages du tutoriel portent la même bille, aux mêmes dimensions. Carrés de 32x32 pixels (ceux de la planche) où la remplacer, pour la page
// dont la source PTC commence par ces octets (4096 au moins) ; aucun pour toute autre image.
inline constexpr int kCarre = 32;
struct Collage {
  uint64_t page;  // Empreinte des 4096 premiers octets de la source
  int x, y;
  bool bleu;  // X au lieu de A
};
std::vector<Collage> Collages(std::span<const uint8_t> source);

// `rvb` : les 32x32 pixels de la page (3 octets chacun), changés sur place d'après la planche redessinée.
void Coller(std::span<const uint8_t> cel, bool bleu, std::span<uint8_t> rvb);

}  // namespace opdarkness::boutons
