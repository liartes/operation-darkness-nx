// opdarkness - allocateur à cache par fil pour les fils de traduction des shaders (od_alloc_fils.h).

#include "od_alloc_fils.h"

// OD_ALLOC_FILS_FORCE : le même code sur PC, dans l'outil od_chaine_deko3d (pour l'essayer hors de la console).
#if defined(__SWITCH__) || defined(OD_ALLOC_FILS_FORCE)

#include <malloc.h>
#include <pthread.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

extern "C" {
#include <rpmalloc.h>

#if defined(__SWITCH__)
// sysconf pour rpmalloc (newlib de la Switch n'en a pas ; cmake/rendu_renut.cmake) : il n'y lit que la page.
long od_rpmalloc_sysconf(int) { return 4096; }
#endif
}

namespace opdarkness::alloc_fils {
namespace {

// Des zones de 16 Mo alignées sur leur taille, en blocs de 64 Ko (la taille des « spans » de rpmalloc, qui les veut alignés sur elle).
constexpr size_t kBloc = 64 * 1024;
constexpr int kDecalageZone = 24;
constexpr size_t kTailleZone = size_t(1) << kDecalageZone;
constexpr size_t kBlocs = kTailleZone / kBloc;
constexpr int kZones = 48;  // 768 Mo au plus

struct Zone {
  uintptr_t debut = 0;
  size_t echec = 0;   // aucun trou d'autant de blocs, ou plus, depuis la dernière libération
  size_t occupes = 0;
  bool occupe[kBlocs] = {};
};
Zone g_zones[kZones];
int g_nombre = 0;  // de zones posées
pthread_mutex_t g_verrou = PTHREAD_MUTEX_INITIALIZER;
enum { kNeuf, kPret, kFini } g_etat = kNeuf;  // sous g_verrou_etat
pthread_mutex_t g_verrou_etat = PTHREAD_MUTEX_INITIALIZER;

// Les zones par adresse : delete, celui de tout le jeu, sait en une lecture si un bloc en vient (4 Go d'adresses sans collision ; une
// zone qui en aurait une n'est pas prise). 0 : rien ; sinon le numéro de l'adresse, plus un. Un pointeur d'une zone n'existe qu'après
// l'inscription de celle-ci : pas de verrou.
std::atomic<uint32_t> g_par_adresse[256];

thread_local bool t_actif = false;

uint32_t Numero(uintptr_t a) { return uint32_t(a >> kDecalageZone) + 1; }
std::atomic<uint32_t>& Case(uintptr_t a) { return g_par_adresse[(a >> kDecalageZone) & 255]; }
bool DansZone(const void* p) { return Case(uintptr_t(p)).load(std::memory_order_relaxed) == Numero(uintptr_t(p)); }

// Le premier trou de n blocs de la zone, ou nullptr. Sous g_verrou.
void* PrendreDans(Zone& z, size_t n) {
  if (!z.debut || n >= z.echec) return nullptr;
  for (size_t i = 0, libres = 0; i < kBlocs; ++i) {
    libres = z.occupe[i] ? 0 : libres + 1;
    if (libres < n) continue;
    const size_t premier = i + 1 - n;
    std::memset(z.occupe + premier, 1, n);
    z.occupes += n;
    return reinterpret_cast<void*>(z.debut + premier * kBloc);
  }
  z.echec = n;
  return nullptr;
}

// Une zone de plus, ou nullptr. Sous g_verrou.
Zone* Agrandir() {
  if (g_nombre == kZones) return nullptr;
  void* m = memalign(kTailleZone, kTailleZone);
  if (!m) return nullptr;
  auto& c = Case(uintptr_t(m));
  if (c.load(std::memory_order_relaxed)) {
    std::free(m);
    return nullptr;
  }
  Zone& z = g_zones[g_nombre++];
  z.debut = uintptr_t(m);
  z.echec = kBlocs + 1;
  c.store(Numero(uintptr_t(m)), std::memory_order_relaxed);
  return &z;
}

// memory_map de rpmalloc : `taille` octets alignés sur 64 Ko (les appels sont rares : les spans sont gardés en cache par rpmalloc).
// Plus gros qu'une zone, ou plus de zone : nullptr, et l'allocation va à newlib.
void* Prendre(size_t taille, size_t* decalage) {
  const size_t n = (taille + kBloc - 1) / kBloc;
  *decalage = 0;
  if (n > kBlocs) return nullptr;
  pthread_mutex_lock(&g_verrou);
  void* p = nullptr;
  for (int k = 0; k < g_nombre && !p; ++k) p = PrendreDans(g_zones[k], n);
  if (!p)
    if (Zone* z = Agrandir()) p = PrendreDans(*z, n);
  pthread_mutex_unlock(&g_verrou);
  return p;
}

// memory_unmap : `liberer` (taille entière) rend les blocs ; 0 = abandon partiel des pages, sans objet ici.
void Rendre(void* adresse, size_t, size_t, size_t liberer) {
  if (!liberer) return;
  const size_t n = (liberer + kBloc - 1) / kBloc;
  pthread_mutex_lock(&g_verrou);
  for (int k = 0; k < g_nombre; ++k) {
    Zone& z = g_zones[k];
    if (uintptr_t(adresse) - z.debut >= kTailleZone) continue;
    std::memset(z.occupe + (uintptr_t(adresse) - z.debut) / kBloc, 0, n);
    z.occupes -= n;
    z.echec = kBlocs + 1;
    break;
  }
  pthread_mutex_unlock(&g_verrou);
}

bool Initialiser() {
  rpmalloc_config_t config;
  std::memset(&config, 0, sizeof(config));
  config.memory_map = Prendre;
  config.memory_unmap = Rendre;
  config.page_size = 4096;
  config.span_size = kBloc;
  return rpmalloc_initialize_config(&config) == 0;
}

void* Allouer(size_t n) {
  if (t_actif) {
    if (void* p = rpmalloc(n ? n : 1)) return p;
  }
  return std::malloc(n ? n : 1);
}

void* AllouerAligne(size_t n, size_t alignement) {
  if (t_actif) {
    if (void* p = rpaligned_alloc(alignement, n ? n : 1)) return p;
  }
  return memalign(alignement, n ? n : 1);
}

void Liberer(void* p) {
  if (!p) return;
  if (DansZone(p)) {
    rpfree(p);
  } else {
    std::free(p);
  }
}

}  // namespace

bool Activer() {
  pthread_mutex_lock(&g_verrou_etat);
  if (g_etat == kNeuf) g_etat = Initialiser() ? kPret : kFini;
  const bool pret = g_etat == kPret;
  pthread_mutex_unlock(&g_verrou_etat);
  if (!pret) return false;
  rpmalloc_thread_initialize();
  t_actif = true;
  return true;
}

void Desactiver() {
  if (!t_actif) return;
  t_actif = false;
  // Les caches du fil rendus au reste de rpmalloc ; ce qu'il a alloué et qui vit encore reste valable.
  rpmalloc_thread_finalize(1);
}

Memoire Terminer() {
  Memoire m;
  pthread_mutex_lock(&g_verrou_etat);
  if (g_etat == kPret) {  // jamais activé : il pourra encore l'être
    rpmalloc_finalize();
    g_etat = kFini;
  }
  pthread_mutex_lock(&g_verrou);
  m.zones = g_nombre;
  for (int k = 0; k < g_nombre; ++k) {
    Zone& z = g_zones[k];
    if (!z.debut) continue;
    if (z.occupes) {
      ++m.gardees;
      continue;
    }
    Case(z.debut).store(0, std::memory_order_relaxed);
    std::free(reinterpret_cast<void*>(z.debut));
    z.debut = 0;
  }
  pthread_mutex_unlock(&g_verrou);
  pthread_mutex_unlock(&g_verrou_etat);
  return m;
}

}  // namespace opdarkness::alloc_fils

// Remplacement des opérateurs globaux (tout le programme : un test de variable locale au fil et d'adresse en plus).
using opdarkness::alloc_fils::Allouer;
using opdarkness::alloc_fils::AllouerAligne;
using opdarkness::alloc_fils::Liberer;

void* operator new(std::size_t n) {
  if (void* p = Allouer(n)) return p;
  throw std::bad_alloc();
}
void* operator new[](std::size_t n) {
  if (void* p = Allouer(n)) return p;
  throw std::bad_alloc();
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { return Allouer(n); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { return Allouer(n); }
void* operator new(std::size_t n, std::align_val_t a) {
  if (void* p = AllouerAligne(n, std::size_t(a))) return p;
  throw std::bad_alloc();
}
void* operator new[](std::size_t n, std::align_val_t a) {
  if (void* p = AllouerAligne(n, std::size_t(a))) return p;
  throw std::bad_alloc();
}
void* operator new(std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
  return AllouerAligne(n, std::size_t(a));
}
void* operator new[](std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
  return AllouerAligne(n, std::size_t(a));
}
void operator delete(void* p) noexcept { Liberer(p); }
void operator delete[](void* p) noexcept { Liberer(p); }
void operator delete(void* p, std::size_t) noexcept { Liberer(p); }
void operator delete[](void* p, std::size_t) noexcept { Liberer(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { Liberer(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { Liberer(p); }
void operator delete(void* p, std::align_val_t) noexcept { Liberer(p); }
void operator delete[](void* p, std::align_val_t) noexcept { Liberer(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { Liberer(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { Liberer(p); }
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept { Liberer(p); }
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept { Liberer(p); }

#else

namespace opdarkness::alloc_fils {
bool Activer() { return false; }
void Desactiver() {}
Memoire Terminer() { return {}; }
}  // namespace opdarkness::alloc_fils

#endif
