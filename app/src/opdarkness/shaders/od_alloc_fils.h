// opdarkness - allocateur à cache par fil pour les fils de traduction des shaders, sur la Switch.
//
// L'allocateur de newlib n'a qu'un verrou pour tout le processus : sur la console, trois fils de traduction
// (glslang, légalisation de SPIRV-Tools, SPIRV-Cross : beaucoup de petites allocations C++) y passaient l'essentiel de
// leur temps (profil de l'essai du 2026-10-23 : _free_r, _malloc_r, mutexLock ; 125 % de charge pour 3 fils).
// Un fil qui appelle Activer() prend ses `new` dans rpmalloc (~/workspace/_tools/rpmalloc-1.4.5, domaine public), dans
// des zones de 16 Mo prises à newlib une à une, quand il en faut une de plus ; les autres fils gardent newlib. `delete` choisit
// d'après l'adresse, depuis n'importe quel fil (rpmalloc accepte les libérations venues d'un autre fil). Plus de zone : repli sur newlib.
// (Une zone unique de 256 Mo jusqu'au 2026-12-30 : pleine avec trois gros shaders à la fois, chaque allocation la parcourait alors en
// entier sous un verrou, 22 s par shader au lieu de 6.)
// Hors de la Switch, sans effet (glibc a déjà des arènes par fil).
#pragma once

namespace opdarkness::alloc_fils {

// Le fil appelant prend ses allocations C++ dans rpmalloc jusqu'à Desactiver(). Rend false si ce n'est pas possible (le fil garde newlib).
bool Activer();
void Desactiver();

// L'installation finie, plus aucun fil actif : les zones vides rendues à newlib, et plus d'Activer() ensuite. Ce qui vit encore (les
// objets statiques nés dans ces fils) reste valable, dans les zones gardées.
struct Memoire {
  int zones = 0, gardees = 0;  // de 16 Mo ; le plus qu'il y en a eu, et ce qu'il en reste
};
Memoire Terminer();

}  // namespace opdarkness::alloc_fils
