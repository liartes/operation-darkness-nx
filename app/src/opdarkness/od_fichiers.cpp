// Voir od_fichiers.h.
#include "od_fichiers.h"

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <system_error>

#include <rex/logging.h>

#if defined(__SWITCH__)
#include <switch.h>
#endif

namespace opdarkness::fichiers {
namespace {
namespace fs = std::filesystem;

// Le default.xex d'où vient le code recompilé (USA) : dans un autre, le code est ailleurs.
constexpr uint32_t kTitre = 0x415407D2, kEntree = 0x82399F88, kMedia = 0x6C01C8CF;
constexpr const char* kAide = "\n\nHow to install the game files:\ngithub.com/liartes/operation-darkness-nx";

struct Fichier {
  const char* nom;
  uint64_t taille;
  uint64_t somme;  // les 8 premiers octets du SHA-256
};
constexpr Fichier kListe[] = {
#include "od_fichiers_liste.inc"
};

std::string Lisible(const fs::path& chemin) {
  const std::string s = chemin.string();
  return s.rfind("sdmc:", 0) == 0 || s.empty() || s[0] != '/' ? s : "sdmc:" + s;
}

uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

// L'en-tête XEX2 : point d'entrée (clé 10100) et identité (clé 40006 : média, version, version de base, titre).
bool EstLeJeu(const fs::path& xex) {
  std::FILE* f = std::fopen(xex.string().c_str(), "rb");
  if (!f) return false;
  uint8_t tete[0x18] = {}, paire[8], identite[16] = {};
  uint32_t entree = 0, ou = 0;
  bool ok = std::fread(tete, 1, sizeof(tete), f) == sizeof(tete) && Be32(tete) == 0x58455832;  // « XEX2 »
  for (uint32_t i = 0, n = ok ? Be32(tete + 0x14) : 0; ok && i < n && i < 256; ++i) {
    ok = std::fread(paire, 1, sizeof(paire), f) == sizeof(paire);
    if (Be32(paire) == 0x00010100) entree = Be32(paire + 4);
    if (Be32(paire) == 0x00040006) ou = Be32(paire + 4);
  }
  ok = ok && ou && std::fseek(f, long(ou), SEEK_SET) == 0 && std::fread(identite, 1, sizeof(identite), f) == sizeof(identite);
  std::fclose(f);
  return ok && entree == kEntree && Be32(identite) == kMedia && Be32(identite + 12) == kTitre;
}

// L'empreinte de la liste elle-même : une liste qui change fait tout relire.
uint64_t EmpreinteDeLaListe() {
  uint64_t e = 0xCBF29CE484222325ull;
  for (const Fichier& f : kListe) e = (e ^ f.somme ^ f.taille) * 0x100000001B3ull;
  return e;
}

#if defined(__SWITCH__)
// Les 8 premiers octets du SHA-256 d'un fichier ; false s'il ne se lit pas jusqu'au bout.
bool Somme(const fs::path& chemin, uint64_t taille, std::vector<uint8_t>& tampon, const std::function<void(uint64_t)>& lus, uint64_t& somme) {
  const int fd = ::open(chemin.string().c_str(), O_RDONLY);
  if (fd < 0) return false;
  Sha256Context contexte;
  sha256ContextCreate(&contexte);
  uint64_t fait = 0;
  while (fait < taille) {
    const auto n = ::read(fd, tampon.data(), size_t(std::min<uint64_t>(tampon.size(), taille - fait)));
    if (n <= 0) break;
    sha256ContextUpdate(&contexte, tampon.data(), size_t(n));
    fait += uint64_t(n);
    lus(fait);
  }
  ::close(fd);
  uint8_t h[SHA256_HASH_SIZE];
  sha256ContextGetHash(&contexte, h);
  somme = uint64_t(Be32(h)) << 32 | Be32(h + 4);
  return fait == taille;
}
#endif

}  // namespace

Probleme Regarder(const fs::path& racine) {
  std::error_code ec;
  if (!fs::is_regular_file(racine / "default.xex", ec)) {
    if (fs::is_regular_file(racine / "game_root" / "default.xex", ec))
      return {"The game files are one folder too deep.\n\nMove what is in\n" + Lisible(racine / "game_root") + "\nto\n" + Lisible(racine) + kAide, true};
    return {"The game files are missing.\n\nCopy the files of your Operation Darkness disc (Xbox 360, USA) to\n" + Lisible(racine) +
                "\nso that default.xex is directly in that folder." + kAide,
            true};
  }
  if (!EstLeJeu(racine / "default.xex"))
    return {"These are not the files of the right game.\n\nThis port only runs the USA release of Operation Darkness for Xbox 360.\n\nLooked at:\n" +
                Lisible(racine / "default.xex") + kAide,
            true};
  for (const char* nom : {"2D", "EFFECT", "event", "FONT", "IGB", "LAYOUT", "MAP", "MOVIE", "MOVIE_SCN", "RULEDATA", "SCR", "STGDATA", "XACT_US", "XUI"})
    if (!fs::is_directory(racine / nom, ec))
      return {std::string("A folder of the game is missing: ") + nom + "\n\nCopy all the files of the disc again to\n" + Lisible(racine) + kAide, true};
  return {};
}

Controle::Controle(fs::path racine, fs::path fait) : racine_(std::move(racine)), fait_(std::move(fait)) {
#if defined(__SWITCH__)
  // « all <empreinte> » : tout était bon. Sinon une première ligne « list <empreinte> », puis le rang de chaque fichier bon.
  std::vector<bool> bons(std::size(kListe));
  if (std::FILE* f = std::fopen(fait_.string().c_str(), "r")) {
    char ligne[64], mot[8];
    unsigned long long e = 0;
    const bool lue = std::fgets(ligne, sizeof(ligne), f) && std::sscanf(ligne, "%7s %llx", mot, &e) == 2 && e == EmpreinteDeLaListe();
    const bool tous = lue && std::string(mot) == "all";
    while (lue && !tous && std::fgets(ligne, sizeof(ligne), f))
      if (const unsigned long i = std::strtoul(ligne, nullptr, 10); ligne[0] >= '0' && ligne[0] <= '9' && i < bons.size()) bons[i] = true;
    std::fclose(f);
    if (tous) return;  // tous les lancements sauf le premier
  }
  for (size_t i = 0; i < bons.size(); ++i)
    if (!bons[i]) a_lire_.push_back(i);
  // Coupé entre le dernier fichier et la ligne « all » : rien à relire, la ligne au prochain contrôle.
#endif
}

Probleme Controle::Lancer(const std::function<void(uint64_t, uint64_t, const char*)>& progres) {
#if defined(__SWITCH__)
  const auto debut = std::chrono::steady_clock::now();
  uint64_t total = 0, avant = 0;
  for (size_t i : a_lire_) total += kListe[i].taille;
  std::vector<uint8_t> tampon(4u << 20);
  std::vector<std::string> mauvais;
  // Le fichier des bons, refait en entier : ceux d'avant, puis les nouveaux au fur et à mesure.
  std::FILE* fait = std::fopen(fait_.string().c_str(), "w");
  if (fait) {
    std::fprintf(fait, "list %016llx\n", (unsigned long long)EmpreinteDeLaListe());
    size_t k = 0;
    for (size_t i = 0; i < std::size(kListe); ++i) {
      if (k < a_lire_.size() && a_lire_[k] == i)
        ++k;
      else
        std::fprintf(fait, "%zu\n", i);
    }
  }
  auto ecrit = std::chrono::steady_clock::now();
  for (size_t i : a_lire_) {
    const Fichier& f = kListe[i];
    const fs::path chemin = racine_ / f.nom;
    progres(avant, total, f.nom);
    std::error_code ec;
    const auto taille = fs::file_size(chemin, ec);
    const char* quoi = nullptr;
    uint64_t somme = 0;
    if (ec) {
      quoi = "missing";
    } else if (taille != f.taille) {
      quoi = "wrong size";
    } else if (!Somme(chemin, f.taille, tampon, [&](uint64_t n) { progres(avant + n, total, f.nom); }, somme)) {
      quoi = "cannot be read";
    } else if (somme != f.somme) {
      quoi = "damaged or different";
    }
    avant += f.taille;
    if (quoi) {
      REXLOG_WARN("[fichiers] {} : {} ({} octets et {:016X} sur le disque)", Lisible(chemin), quoi, f.taille, f.somme);
      mauvais.push_back(std::string(f.nom) + " (" + quoi + ")");
    } else if (fait) {
      std::fprintf(fait, "%zu\n", i);
      if (const auto t = std::chrono::steady_clock::now(); t - ecrit > std::chrono::seconds(2)) {  // 5 300 fichiers : pas un par un
        std::fflush(fait);
        ecrit = t;
      }
    }
  }
  if (fait) std::fclose(fait);
  REXLOG_INFO("[fichiers] {} fichiers comparés à ceux du disque ({} Mo) en {:.0f} s : {} mauvais", a_lire_.size(), total >> 20,
              std::chrono::duration<double>(std::chrono::steady_clock::now() - debut).count(), mauvais.size());
  if (mauvais.empty()) {
    if (std::FILE* f = std::fopen(fait_.string().c_str(), "w")) {
      std::fprintf(f, "all %016llx\n", (unsigned long long)EmpreinteDeLaListe());
      std::fclose(f);
    }
    return {};
  }
  constexpr size_t kMontres = 5;
  std::string texte = "Some game files are not the same as on the disc:\n\n";
  for (size_t i = 0; i < std::min(mauvais.size(), kMontres); ++i) texte += mauvais[i] + "\n";
  if (mauvais.size() > kMontres) texte += "and " + std::to_string(mauvais.size() - kMontres) + " more (the list is in the log)\n";
  texte += "\nThe game may crash. Copy these files to the SD card again. If this message comes back, extract them again from your disc "
           "image, or check the SD card.\n\nThe game starts after this message.";
  return {texte + kAide, false};
#else
  (void)progres;
  return {};
#endif
}

void Montrer(const Probleme& probleme) {
  if (probleme.message.empty()) return;
  std::fprintf(stderr, "[fichiers] %s\n", probleme.message.c_str());
  std::fflush(stderr);
#if defined(__SWITCH__)
  ErrorApplicationConfig config;
  if (R_SUCCEEDED(errorApplicationCreate(&config, probleme.message.c_str(), nullptr))) errorApplicationShow(&config);
#endif
}

}  // namespace opdarkness::fichiers
