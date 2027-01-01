// Voir od_paquet.h.
#include "od_paquet.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <system_error>

#include <zstd.h>

#include "od_marque.h"

namespace opdarkness::paquet {
namespace {

// Les structures de banjo_renut_deko3d.cpp (PackageHeader, PackageEntry, InstalledInfo) et de shader_cache.h.
struct Entete {
  char magie[4];
  uint32_t version, nombre, dictionnaire, table, donnees, infos, taille_infos;
};
static_assert(sizeof(Entete) == 32);
#pragma pack(push, 1)
struct Entree {
  uint64_t empreinte;
  uint32_t decalage, compresse, taille, etage;
  uint32_t booleens[8];
};
#pragma pack(pop)
static_assert(sizeof(Entree) == 56);
struct Info {
  uint32_t spec, sommets_memoire, textures, export_memoire[8], constantes[8];
  uint32_t entrees_debut, entrees, litteraux_debut, litteraux, drapeaux;
};
static_assert(sizeof(Info) == 96 && sizeof(xenosrecomp_renut::EntreeVertex) == 8);

// Un dictionnaire « brut » (sans la signature de zstd) : les trames n'y renvoient pas.
constexpr std::string_view kDictionnaire = "opdarkness: no dictionary, the frames stand alone ";

template <typename T>
void Ajouter(std::vector<uint8_t>& o, const T* p, size_t n) {
  const auto* b = reinterpret_cast<const uint8_t*>(p);
  o.insert(o.end(), b, b + n * sizeof(T));
}

void Aligner(std::vector<uint8_t>& o) { o.resize((o.size() + 7) & ~size_t(7)); }

bool LireFichier(const std::filesystem::path& chemin, std::vector<uint8_t>& o) {
  std::FILE* f = std::fopen(chemin.string().c_str(), "rb");
  if (!f) return false;
  std::fseek(f, 0, SEEK_END);
  const long n = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  o.resize(n > 0 ? size_t(n) : 0);
  const bool ok = n > 0 && std::fread(o.data(), 1, o.size(), f) == o.size();
  std::fclose(f);
  return ok;
}

}  // namespace

void Booleens(const std::string& glsl, uint32_t masque[8]) {
  static constexpr std::string_view kCle = "#define SPIRV_CROSS_CONSTANT_ID_";
  std::fill(masque, masque + 8, 0u);
  for (size_t p = glsl.find(kCle); p != std::string::npos; p = glsl.find(kCle, p + 1)) {
    size_t q = p + kCle.size();
    unsigned id = 0;
    while (q < glsl.size() && glsl[q] >= '0' && glsl[q] <= '9') id = id * 10 + unsigned(glsl[q++] - '0');
    if (q < glsl.size() && glsl[q] == ' ' && id >= 1000 && id < 1256) masque[(id - 1000) / 32] |= 1u << ((id - 1000) % 32);
  }
}

bool Faire(uint64_t empreinte, const xenosrecomp_renut::Shader& fiche, const std::string& glsl, Element& e) {
  e.empreinte = empreinte;
  e.pixel = fiche.pixel;
  e.fiche = fiche;
  e.fiche.hlsl.clear();
  e.taille = uint32_t(glsl.size());
  Booleens(glsl, e.booleens);
  e.trame.resize(ZSTD_compressBound(glsl.size()));
  // Niveau 1 : le zstd de la base n'a que cette méthode (gpu.cmake, port 1495).
  const size_t n = ZSTD_compress(e.trame.data(), e.trame.size(), glsl.data(), glsl.size(), 1);
  if (glsl.empty() || ZSTD_isError(n)) return false;
  e.trame.resize(n);
  return true;
}

bool Lire(const std::filesystem::path& chemin, std::vector<Element>& elements) {
  elements.clear();
  std::vector<uint8_t> o;
  Entete t;
  if (!LireFichier(chemin, o) || o.size() < sizeof(t)) return false;
  std::memcpy(&t, o.data(), sizeof(t));
  uint32_t nombres[2];
  const uint64_t debut_infos = uint64_t(t.infos) + 24;
  if (std::memcmp(t.magie, "BDKG", 4) != 0 || t.version != 2 || t.donnees > o.size() ||
      uint64_t(t.table) + uint64_t(t.nombre) * sizeof(Entree) > o.size() || uint64_t(t.infos) + t.taille_infos > o.size() ||
      t.taille_infos < 24 || std::memcmp(o.data() + t.infos, kMarquePaquet, 16) != 0)
    return false;
  std::memcpy(nombres, o.data() + t.infos + 16, sizeof(nombres));
  const uint64_t debut_entrees = debut_infos + uint64_t(t.nombre) * sizeof(Info), debut_litteraux = debut_entrees + uint64_t(nombres[0]) * 8;
  if (debut_litteraux + uint64_t(nombres[1]) * 20 != uint64_t(t.infos) + t.taille_infos) return false;
  for (uint32_t i = 0; i < t.nombre; ++i) {
    Entree x;
    Info n;
    std::memcpy(&x, o.data() + t.table + i * sizeof(x), sizeof(x));
    std::memcpy(&n, o.data() + debut_infos + i * sizeof(n), sizeof(n));
    const uint64_t debut = uint64_t(t.donnees) + x.decalage;
    if (debut + x.compresse > o.size() || uint64_t(n.entrees_debut) + n.entrees > nombres[0] ||
        uint64_t(n.litteraux_debut) + n.litteraux > nombres[1]) {
      elements.clear();
      return false;
    }
    Element e;
    e.empreinte = x.empreinte;
    e.pixel = x.etage == 4;
    e.taille = x.taille;
    std::memcpy(e.booleens, x.booleens, sizeof(e.booleens));
    e.trame.assign(o.begin() + ptrdiff_t(debut), o.begin() + ptrdiff_t(debut + x.compresse));
    auto& f = e.fiche;
    f.pixel = e.pixel;
    f.spec_constants_mask = n.spec;
    f.vertex_fetch_memory_mask = n.sommets_memoire;
    f.texture_fetch_mask = n.textures;
    std::memcpy(f.mem_export_constants, n.export_memoire, sizeof(n.export_memoire));
    std::memcpy(f.float_constants, n.constantes, sizeof(n.constantes));
    f.shader_flags = n.drapeaux;
    f.entrees.resize(n.entrees);
    std::memcpy(f.entrees.data(), o.data() + debut_entrees + uint64_t(n.entrees_debut) * 8, size_t(n.entrees) * 8);
    f.literaux.resize(n.litteraux);
    std::memcpy(f.literaux.data(), o.data() + debut_litteraux + uint64_t(n.litteraux_debut) * 20, size_t(n.litteraux) * 20);
    elements.push_back(std::move(e));
  }
  return true;
}

bool Ecrire(const std::filesystem::path& chemin, std::vector<Element>& elements, size_t* octets) {
  std::sort(elements.begin(), elements.end(), [](const Element& a, const Element& b) { return a.empreinte < b.empreinte; });
  std::vector<Entree> table;
  std::vector<Info> infos;
  std::vector<uint8_t> donnees, entrees, litteraux;
  for (const Element& e : elements) {
    const auto& f = e.fiche;
    Entree x{e.empreinte, uint32_t(donnees.size()), uint32_t(e.trame.size()), e.taille, e.pixel ? 4u : 0u, {}};
    std::memcpy(x.booleens, e.booleens, sizeof(x.booleens));
    table.push_back(x);
    donnees.insert(donnees.end(), e.trame.begin(), e.trame.end());
    Aligner(donnees);
    Info n{};
    n.spec = f.spec_constants_mask;
    n.sommets_memoire = f.vertex_fetch_memory_mask;
    n.textures = f.texture_fetch_mask;
    std::memcpy(n.export_memoire, f.mem_export_constants, sizeof(n.export_memoire));
    std::memcpy(n.constantes, f.float_constants, sizeof(n.constantes));
    n.entrees_debut = uint32_t(entrees.size() / 8);
    n.entrees = uint32_t(f.entrees.size());
    n.litteraux_debut = uint32_t(litteraux.size() / 20);
    n.litteraux = uint32_t(f.literaux.size());
    n.drapeaux = f.shader_flags;
    infos.push_back(n);
    Ajouter(entrees, f.entrees.data(), f.entrees.size());
    Ajouter(litteraux, f.literaux.data(), f.literaux.size());
  }
  std::vector<uint8_t> o(sizeof(Entete));
  Ajouter(o, kDictionnaire.data(), kDictionnaire.size());
  Aligner(o);
  Entete t{{'B', 'D', 'K', 'G'}, 2, uint32_t(table.size()), uint32_t(o.size() - sizeof(Entete)), uint32_t(o.size()), 0, 0, 0};
  Ajouter(o, table.data(), table.size());
  t.infos = uint32_t(o.size());
  Ajouter(o, kMarquePaquet, 16);
  const uint32_t nombres[2] = {uint32_t(entrees.size() / 8), uint32_t(litteraux.size() / 20)};
  Ajouter(o, nombres, 2);
  Ajouter(o, infos.data(), infos.size());
  Ajouter(o, entrees.data(), entrees.size());
  Ajouter(o, litteraux.data(), litteraux.size());
  t.taille_infos = uint32_t(o.size() - t.infos);
  Aligner(o);
  t.donnees = uint32_t(o.size());  // en dernier : la base prend tout ce qui suit pour les données
  std::memcpy(o.data(), &t, sizeof(t));
  Ajouter(o, donnees.data(), donnees.size());
  if (octets) *octets = o.size();

  const std::string tmp = chemin.string() + ".tmp";
  std::FILE* f = std::fopen(tmp.c_str(), "wb");
  if (!f) return false;
  const bool ecrit = std::fwrite(o.data(), 1, o.size(), f) == o.size() && std::fflush(f) == 0;
  if (std::fclose(f) != 0 || !ecrit) return false;
  std::error_code ec;
  std::filesystem::rename(tmp, chemin, ec);
  if (ec) {  // la carte SD de la Switch : un renommage ne remplace pas un fichier qui existe
    std::filesystem::remove(chemin, ec);
    ec.clear();
    std::filesystem::rename(tmp, chemin, ec);
  }
  return !ec;
}

}  // namespace opdarkness::paquet
