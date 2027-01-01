// opdarkness - les fichiers du jeu du joueur regardés avant tout, et ce qui ne va pas dit à l'écran (la fenêtre d'erreur de la Switch)
// au lieu d'un jeu qui se ferme aussitôt. Repris de ds2-nx (app/src/ds2_game_files.h, 2026-12-04) le 2026-12-30.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace opdarkness::fichiers {

struct Probleme {
  std::string message;  // vide : tout va bien ; en anglais, le joueur le lit
  bool fatal = false;   // le jeu ne peut pas démarrer
};

// 'racine' : le dossier des fichiers du disque, ou celui où on les attend. Rapide : à chaque lancement.
Probleme Regarder(const std::filesystem::path& racine);

// Le premier lancement : chaque fichier comparé à celui du disque (taille et SHA-256, od_fichiers_liste.inc), ce que Regarder ne voit pas :
// une mauvaise copie, une carte SD qui fatigue, une image disque abîmée. 'fait' (files_checked.txt, à côté du .nro) garde les fichiers
// trouvés bons : un contrôle interrompu reprend où il en était, les mauvais sont relus à chaque lancement jusqu'à être bons, et quand
// tout est bon le fichier n'a plus qu'une ligne.
class Controle {
 public:
  Controle(std::filesystem::path racine, std::filesystem::path fait);
  bool Utile() const { return !a_lire_.empty(); }
  // Long (4,6 Go) : sur un fil à lui. 'progres' : octets lus, sur combien, et le fichier.
  Probleme Lancer(const std::function<void(uint64_t, uint64_t, const char*)>& progres);

 private:
  std::filesystem::path racine_, fait_;
  std::vector<size_t> a_lire_;  // rangs dans la liste
};

// Le montre et attend le joueur (PC : seulement une ligne sur stderr).
void Montrer(const Probleme& probleme);

}  // namespace opdarkness::fichiers
