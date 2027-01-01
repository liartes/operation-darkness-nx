// Voir od_boutons.h.
#include "od_boutons.h"

#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>

#include "od_boutons_dessin.h"

#if defined(__SWITCH__)
REXCVAR_DECLARE(bool, input_xbox_layout);  // sdk/src/input/switch/switch_input_driver.cpp
#endif

REXCVAR_DEFINE_STRING(od_button_icons, "auto", "OpDarkness",
                      "Button pictures and names in the game: auto (Nintendo on the Switch, Xbox on the PC), nintendo or xbox. Read at start");

namespace opdarkness::boutons {
namespace {

std::vector<uint8_t> Lire(const std::filesystem::path& chemin) {
  std::vector<uint8_t> d;
  if (FILE* f = rex::filesystem::OpenFile(chemin, "rb")) {
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    d.resize(n > 0 ? size_t(n) : 0);
    if (std::fread(d.data(), 1, d.size(), f) != d.size()) d.clear();
    std::fclose(f);
  }
  return d;
}

bool Ecrire(const std::filesystem::path& chemin, const std::vector<uint8_t>& d) {
  FILE* f = rex::filesystem::OpenFile(chemin, "wb");
  if (!f) return false;
  const bool ecrit = std::fwrite(d.data(), 1, d.size(), f) == d.size();
  return (std::fclose(f) == 0) && ecrit;
}

// Un fichier du jeu refait par `faire` (qui rend le nombre de changements, 0 : fichier inattendu), gardé dans cache/ et servi à la place de l'autre.
// Le nom dit tout ce dont le résultat dépend ; la marque, l'empreinte de son contenu : une écriture coupée ne se prend pas pour lui.
std::vector<uint8_t> Refaire(const std::filesystem::path& racine, const char* chemin, const std::string& prefixe, const char* quoi,
                             const std::function<int(std::vector<uint8_t>&)>& faire) {
  const auto debut = std::chrono::steady_clock::now();
  std::vector<uint8_t> contenu = Lire(racine / chemin);
  if (contenu.empty()) return {};
  const std::filesystem::path dossier = rex::filesystem::GetExecutableFolder() / "cache";
  const std::string nom = fmt::format("{}_{:016x}", prefixe, Empreinte(contenu));
  const std::filesystem::path fichier = dossier / (nom + std::filesystem::path(chemin).extension().string()), marque = dossier / (nom + ".ok");
  const auto texte = [](const std::vector<uint8_t>& d) { return fmt::format("{:016x}", Empreinte(d)); };
  std::vector<uint8_t> garde = Lire(fichier);
  const std::vector<uint8_t> dit = Lire(marque);
  const bool deja = garde.size() == contenu.size() && std::string(dit.begin(), dit.end()) == texte(garde);
  int changes = 0;
  if (deja) {
    contenu = std::move(garde);
  } else {
    changes = faire(contenu);
    std::error_code ec;
    std::filesystem::create_directories(dossier, ec);
    const std::string t = texte(contenu);
    if (!changes || !Ecrire(fichier, contenu) || !Ecrire(marque, {t.begin(), t.end()})) {
      REXLOG_WARN("[boutons] {} : {}, comme sur la Xbox 360", quoi, changes ? "écriture impossible dans cache/" : "fichier inattendu");
      return {};
    }
  }
  rex::filesystem::SetHostFileOverride("/" + std::string(chemin), fichier);
  REXLOG_INFO("[boutons] {} : noms de la Switch, {} en {:.0f} ms", quoi, deja ? "déjà faits, lus" : fmt::format("faits ({} changements)", changes),
              std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - debut).count());
  return contenu;
}

std::vector<uint8_t> g_planche;  // redessinée ; vide : images de la Xbox 360. Écrite avant le moteur, lue ensuite

}  // namespace

const std::vector<uint8_t>& Planche() { return g_planche; }

void Preparer(const std::filesystem::path& racine) {
  const std::string mode = REXCVAR_GET(od_button_icons);
#if defined(__SWITCH__)
  const bool nintendo = mode != "xbox", par_position = REXCVAR_GET(input_xbox_layout);
#else
  const bool nintendo = mode == "nintendo", par_position = false;
#endif
  if (!nintendo) return;
  g_planche = Refaire(racine, "2D/ICON/m08_ico1000a.cel", fmt::format("buttons_v{}_{}", kVersionDessin, par_position ? "position" : "letter"),
                      "images des boutons", [&](std::vector<uint8_t>& d) { return Redessiner(d, Lire(racine / "XUI" / "xarialuni.ttf"), par_position); });
  Refaire(racine, "XUI/sop_0002_000.xzp", fmt::format("title_v{}", kVersionTitre), "écran titre", EcranTitre);
  Refaire(racine, "TEXT/List_2.bin", fmt::format("text_v{}", kVersionPhrases), "phrases", Phrases);
}

}  // namespace opdarkness::boutons
