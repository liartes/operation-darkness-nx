// Voir od_installation.h.
#include "od_installation.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <system_error>
#include <vector>

#include <fmt/format.h>

#include "od_alloc_fils.h"
#include "od_chaine_deko3d.h"
#include "od_conteneurs.h"
#include "od_paquet.h"

namespace opdarkness::installation {
namespace {

using Horloge = std::chrono::steady_clock;
double Depuis(Horloge::time_point t) { return std::chrono::duration<double, std::milli>(Horloge::now() - t).count(); }

void Captures(const std::filesystem::path& dossier, conteneurs::Liste& liste) {
  std::error_code ec;
  std::vector<uint8_t> o;
  for (const auto& e : std::filesystem::directory_iterator(dossier, ec)) {
    if (e.path().extension() != ".bin") continue;
    std::FILE* f = std::fopen(e.path().string().c_str(), "rb");
    if (!f) continue;
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    o.resize(n > 0 && n < (1 << 22) ? size_t(n) : 0);
    const bool lu = !o.empty() && std::fread(o.data(), 1, o.size(), f) == o.size();
    std::fclose(f);
    if (lu) conteneurs::Chercher(o.data(), o.size(), "shader_capture/" + e.path().filename().string(), liste);
  }
}

// Traduit `liste` et l'ajoute à `elements` ; progression de `de` à `a` pour mille.
void Traduire(const conteneurs::Liste& liste, std::vector<paquet::Element>& elements, const Reglages& rg, const Progres& progres, int de, int a,
              Bilan& b) {
  std::vector<const uint8_t*> blocs;
  for (const auto& [empreinte, c] : liste) blocs.push_back(c.donnees.data());
  chaine_deko3d::Reglages r;
  r.fils = std::max(1, std::min<int>(rg.fils, int(blocs.size())));
  r.placer = rg.placer;
  r.allocateur_par_fil = rg.allocateur_par_fil && r.fils > 1;
  std::vector<chaine_deko3d::Resultat> resultats;
  chaine_deko3d::TraduireGlslTous(blocs, resultats, r, [&](size_t fait, size_t total) {
    if (progres) progres(de + int(double(a - de) * double(fait) / double(std::max<size_t>(total, 1))), nullptr);
  });
  size_t i = 0;
  for (const auto& [empreinte, c] : liste) {
    const auto& s = resultats[i++];
    paquet::Element e;
    if (s.ok && paquet::Faire(empreinte, s.shader, s.glsl, e)) {
      elements.push_back(std::move(e));
      ++b.nouveaux;
    } else {
      ++b.echecs;
      b.erreurs += fmt::format("{} ({}) : {} : {}\n", conteneurs::Nom(empreinte, c), c.fichier, s.ok ? "zstd" : s.etape, s.erreur.substr(0, 300));
    }
  }
}

void Ecrire(const std::filesystem::path& chemin, std::vector<paquet::Element>& elements, Bilan& b) {
  const auto t = Horloge::now();
  b.shaders = elements.size();
  b.ok = !elements.empty() && paquet::Ecrire(chemin, elements, &b.octets);
  b.ms_ecriture = Depuis(t);
}

Bilan ToutFaire(const uint8_t* image, size_t taille_image, const std::filesystem::path& racine, const std::filesystem::path& captures,
                const std::filesystem::path& chemin, const Reglages& rg, const Progres& progres) {
  Bilan b;
  conteneurs::Liste liste;
  std::vector<paquet::Element> elements;
  Captures(captures, liste);
  constexpr int kFinRecherche = 150, kFinTraduction = 990;  // sur la Lite : recherche 12 s, traduction 68 s
  if (progres) progres(0, "Looking for the shaders in the game files");
  auto t = Horloge::now();
  conteneurs::Reglages rc;
  rc.fils = rg.fils;
  rc.placer = rg.placer;
  rc.allocateur_par_fil = rg.allocateur_par_fil;
  const auto bc = conteneurs::ChercherDansLeJeu(image, taille_image, racine, liste, rc, [&](size_t fait, size_t total) {
    if (progres) progres(int(kFinRecherche * fait / std::max<size_t>(total, 1)), nullptr);
  });
  b.fichiers = bc.fichiers;
  b.illisibles = bc.echecs;
  b.ms_recherche = Depuis(t);
  if (progres) progres(kFinRecherche, "Translating the shaders");
  t = Horloge::now();
  Traduire(liste, elements, rg, progres, kFinRecherche, kFinTraduction, b);
  b.ms_traduction = Depuis(t);
  if (progres) progres(kFinTraduction, "Writing the shaders");
  Ecrire(chemin, elements, b);
  return b;
}

Bilan CompleterLePaquet(const std::filesystem::path& captures, const std::filesystem::path& chemin, const Reglages& rg) {
  Bilan b;
  conteneurs::Liste liste;
  std::vector<paquet::Element> elements;
  auto t = Horloge::now();
  if (!paquet::Lire(chemin, elements)) return b;
  Captures(captures, liste);
  for (const auto& e : elements) liste.erase(e.empreinte);
  b.ms_recherche = Depuis(t);
  b.shaders = elements.size();
  b.ok = true;
  if (liste.empty()) return b;
  t = Horloge::now();
  Traduire(liste, elements, rg, {}, 0, 0, b);
  b.ms_traduction = Depuis(t);
  if (b.nouveaux) Ecrire(chemin, elements, b);
  return b;
}

// Les conteneurs, les textes et le paquet sont détruits : la mémoire des fils de traduction peut être rendue.
Bilan Rendre(Bilan b, const Reglages& rg) {
  if (!rg.allocateur_par_fil) return b;
  const auto m = alloc_fils::Terminer();
  b.zones = m.zones;
  b.zones_gardees = m.gardees;
  return b;
}

}  // namespace

Bilan Installer(const uint8_t* image, size_t taille_image, const std::filesystem::path& racine, const std::filesystem::path& captures,
                const std::filesystem::path& paquet, const Reglages& rg, const Progres& progres) {
  return Rendre(ToutFaire(image, taille_image, racine, captures, paquet, rg, progres), rg);
}

Bilan Completer(const std::filesystem::path& captures, const std::filesystem::path& paquet, const Reglages& rg) {
  return Rendre(CompleterLePaquet(captures, paquet, rg), rg);
}

}  // namespace opdarkness::installation
