// opdarkness - l'installation des shaders du jeu par la console, depuis les fichiers du joueur (docs/ultimate-rebase-plan.md, étape 6) :
// les conteneurs de default.xex et des .igb (od_conteneurs.h) traduits (od_chaine_deko3d.h) dans deko3d_glsl.bin (od_paquet.h), que le
// moteur lit à la place d'un paquet fait sur PC. D'après la 1.0.0 (src/od_installation.cpp) et ds2-nx.
// Rien du moteur ni du SDK ici : l'outil PC (od_chaine_deko3d --installer) fait la même chose que la console.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace opdarkness::installation {

struct Reglages {
  int fils = 3;
  bool placer = true;               // Switch : chaque fil sur son cœur
  bool allocateur_par_fil = true;   // Switch : od_alloc_fils.h
};

struct Bilan {
  bool ok = false;        // le paquet est écrit, ou il n'y avait rien à faire
  size_t shaders = 0;     // dans le paquet
  size_t nouveaux = 0;    // traduits cette fois
  size_t echecs = 0;      // non traduits (nommés dans 'erreurs')
  size_t fichiers = 0, illisibles = 0;
  size_t octets = 0;
  int zones = 0, zones_gardees = 0;  // de l'allocateur par fil (od_alloc_fils.h, Memoire)
  double ms_recherche = 0, ms_traduction = 0, ms_ecriture = 0;
  std::string erreurs;
};

// Où en est le travail : pour mille, et le texte de l'étape (nullptr : le même). Depuis plusieurs fils, un à la fois.
using Progres = std::function<void(int, const char*)>;

// Tout : l'image de default.xex en mémoire, les .igb sous `racine`, les conteneurs gardés par le moteur dans `captures`.
Bilan Installer(const uint8_t* image, size_t taille_image, const std::filesystem::path& racine, const std::filesystem::path& captures,
                const std::filesystem::path& paquet, const Reglages& reglages, const Progres& progres);

// Seulement les shaders de `captures` (ceux qui manquaient au paquet lors des parties d'avant) qui manquent au paquet ;
// nouveaux = 0 et ok s'il n'en manque pas. Sans paquet valable : ok = false, rien n'est fait.
Bilan Completer(const std::filesystem::path& captures, const std::filesystem::path& paquet, const Reglages& reglages);

}  // namespace opdarkness::installation
