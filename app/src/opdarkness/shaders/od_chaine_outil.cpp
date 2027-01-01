// opdarkness - outil PC : la chaîne de traduction de la console (od_chaine_deko3d.cpp) sur un dossier de conteneurs, pour
// comparer chaque étape à celle des scripts (tools/linux/switch_shaders.sh) et à ce que fait la console.
//   od_chaine_deko3d <dossier de conteneurs> <sortie> [--no-uam] [--threads N] [--thread-alloc]
//     les conteneurs : out/renut_shader_dump ({vs,ps}_<xxh3>.bin)
//   od_chaine_deko3d --containers <image.bin> <racine du jeu> <sortie>
//     la recherche de la console (od_conteneurs.cpp) : <sortie>/{vs,ps}_<xxh3>.bin et sources.csv
//   od_chaine_deko3d --textes <dossier> <sortie> [--threads N]
//     seulement les étapes sur le texte, à partir du GLSL Vulkan que rend SPIRV-Cross (vk/ de la sortie d'avant) : <sortie>/<nom>.etapes,
//     le texte dans la forme de DXC (vk), le texte converti (conversion) puis celui de chaque passe qui l'a changé, chacun derrière une ligne « \x01<étape> ». Lu par
//     tools/od_chaine_verif.py, qui refait chaque étape avec les scripts de la base.
//   od_chaine_deko3d --installer <image.bin> <racine du jeu> <captures> <deko3d_glsl.bin> [--threads N]
//     l'installation de la console (od_installation.cpp) ; un paquet déjà là : seulement les captures qui lui manquent.

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "od_chaine_deko3d.h"
#include "od_conteneurs.h"
#include "od_deko3d_glsl.h"
#include "od_installation.h"
#include "od_passes_glsl.h"
#include "od_retouches.h"

namespace {

int Containers(const char* image, const char* root, const char* output) {
  namespace dc = opdarkness::conteneurs;
  std::ifstream f(image, std::ios::binary);
  const std::vector<uint8_t> img((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  dc::Liste liste;
  const dc::Bilan b = dc::ChercherDansLeJeu(img.data(), img.size(), root, liste);
  std::filesystem::create_directories(output);
  std::ofstream csv(std::filesystem::path(output) / "sources.csv");
  csv << "shader,file\n";
  size_t vs = 0;
  for (const auto& [hash, c] : liste) {
    const std::string name = dc::Nom(hash, c);
    csv << name << ',' << c.fichier << '\n';
    std::ofstream(std::filesystem::path(output) / (name + ".bin"), std::ios::binary)
        .write(reinterpret_cast<const char*>(c.donnees.data()), std::streamsize(c.donnees.size()));
    vs += c.vertex;
  }
  std::printf("%zu game files read (%zu entries inflated, %zu failures, %.1f MB); %zu shaders (%zu vs); reading %.0f ms, "
              "inflating %.0f ms, checking %.0f ms, total %.0f ms\n",
              b.fichiers, b.compresses, b.echecs, b.octets / 1e6, liste.size(), vs, b.ms_lecture, b.ms_lzx,
              b.ms_recherche, b.ms_total);
  return b.echecs ? 2 : 0;
}

int Textes(const std::filesystem::path& entree, const std::filesystem::path& sortie, int fils) {
  std::vector<std::filesystem::path> fichiers;
  for (const auto& e : std::filesystem::directory_iterator(entree)) fichiers.push_back(e.path());
  std::sort(fichiers.begin(), fichiers.end());
  std::filesystem::create_directories(sortie);
  std::atomic<size_t> suivant{0}, faits{0};
  std::mutex verrou;
  std::vector<std::pair<std::string, double>> durees;  // de chaque étape, tous shaders confondus
  for (const auto& p : opdarkness::passes_glsl::Passes()) durees.emplace_back(p.nom, 0);
  const auto travail = [&] {
    std::vector<double> ms(durees.size());
    for (size_t i; (i = suivant.fetch_add(1)) < fichiers.size();) {
      std::ifstream f(fichiers[i], std::ios::binary);
      const std::string vk((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
      const std::string nom = fichiers[i].filename().string();
      const bool vertex = nom[0] == 'v' || nom[0] == 'V';
      std::string t, erreur;
      const std::string forme = opdarkness::deko3d_glsl::NomsDeDxc(vk);
      if (!opdarkness::deko3d_glsl::Convertir(forme, vertex, t, erreur)) {
        std::fprintf(stderr, "%s: %s\n", nom.c_str(), erreur.c_str());
        continue;
      }
      std::string s = "\x01" "vk\n" + forme + "\x01" "conversion\n" + t;
      const auto& passes = opdarkness::passes_glsl::Passes();
      for (size_t k = 0; k < passes.size(); ++k) {
        const auto& p = passes[k];
        if (p.etage != opdarkness::passes_glsl::kDeux && (p.etage == opdarkness::passes_glsl::kVertex) != vertex) continue;
        const auto debut = std::chrono::steady_clock::now();
        std::string u = p.vskill ? opdarkness::passes_glsl::VsKill(t, vertex) : p.fonction(t);
        ms[k] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - debut).count();
        if (u == t) continue;
        t = std::move(u);
        s += std::string("\x01") + p.nom + "\n" + t;
      }
      if (opdarkness::retouches::Glsl(nom.substr(0, nom.find('.')), t) == opdarkness::retouches::kFaite) s += "\x01" "retouches\n" + t;
      std::ofstream(sortie / (nom.substr(0, nom.find('.')) + ".etapes"), std::ios::binary) << s;
      ++faits;
    }
    std::lock_guard<std::mutex> l(verrou);
    for (size_t k = 0; k < ms.size(); ++k) durees[k].second += ms[k];
  };
  std::vector<std::thread> t;
  for (int k = 0; k < std::max(fils, 1); ++k) t.emplace_back(travail);
  for (auto& x : t) x.join();
  std::sort(durees.begin(), durees.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
  std::printf("%zu/%zu shaders ;", faits.load(), fichiers.size());
  for (const auto& [nom, ms] : durees) std::printf(" %s %.0f ms", nom.c_str(), ms);
  std::printf("\n");
  return faits == fichiers.size() ? 0 : 2;
}

int Installer(const char* image, const char* racine, const char* captures, const char* paquet, int fils) {
  namespace in = opdarkness::installation;
  in::Reglages rg;
  rg.fils = fils;
  rg.allocateur_par_fil = false;  // celui de la console, plus lent ici que la glibc
  std::ifstream f(image, std::ios::binary);
  const std::vector<uint8_t> img((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  in::Bilan b = in::Completer(captures, paquet, rg);
  const bool complement = b.ok;
  int dernier = -1;
  if (!complement)
    b = in::Installer(img.data(), img.size(), racine, captures, paquet, rg, [&](int pm, const char* etape) {
      if (etape) std::printf("%4d %s\n", pm, etape);
      if (pm < dernier) std::printf("%4d après %d\n", pm, dernier);
      dernier = pm;
    });
  std::printf("%s%s : %zu shaders dont %zu nouveaux, %zu échecs ; %zu fichiers lus, %zu illisibles ; recherche %.0f ms, traduction %.0f ms, "
              "écriture %.0f ms ; %zu octets\n%s",
              b.ok ? "fait" : "ÉCHEC", complement ? " (complément)" : "", b.shaders, b.nouveaux, b.echecs, b.fichiers, b.illisibles,
              b.ms_recherche, b.ms_traduction, b.ms_ecriture, b.octets, b.erreurs.c_str());
  return b.ok && !b.echecs ? 0 : 2;
}

}  // namespace

int main(int argc, char** argv) {
  for (int i = 1; i < argc; ++i)  // la réduction 4x4 du jeu, à 16 lectures (od_retouches.h)
    if (std::strcmp(argv[i], "--sans-moyenne") == 0) opdarkness::retouches::Courants().moyenne = false;
  if (argc >= 5 && std::strcmp(argv[1], "--containers") == 0) return Containers(argv[2], argv[3], argv[4]);
  if (argc >= 6 && std::strcmp(argv[1], "--installer") == 0)
    return Installer(argv[2], argv[3], argv[4], argv[5], argc >= 8 && std::strcmp(argv[6], "--threads") == 0 ? std::atoi(argv[7]) : 8);
  if (argc >= 4 && std::strcmp(argv[1], "--textes") == 0) {
    int fils = 8;
    for (int i = 4; i + 1 < argc; ++i)
      if (std::strcmp(argv[i], "--threads") == 0) fils = std::atoi(argv[++i]);
    return Textes(argv[2], argv[3], fils);
  }
  if (argc < 3) {
    std::fprintf(stderr, "usage: %s <containers folder> <output> [--no-uam] [--threads N] [--thread-alloc]\n", argv[0]);
    return 1;
  }
  opdarkness::chaine_deko3d::Reglages reglages;
  for (int i = 3; i < argc; ++i) {
    if (std::strcmp(argv[i], "--no-uam") == 0) reglages.uam = false;
    if (std::strcmp(argv[i], "--threads") == 0 && i + 1 < argc) reglages.fils = std::atoi(argv[++i]);
    if (std::strcmp(argv[i], "--thread-alloc") == 0) reglages.allocateur_par_fil = true;
  }
  return opdarkness::chaine_deko3d::Essai(argv[1], argv[2], reglages) > 0 ? 0 : 2;
}
