// Voir od_demarrage.h.
#include "od_demarrage.h"

#include <algorithm>
#include <chrono>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>

#include "od_boutons.h"
#include "od_ecran.h"
#include "od_fichiers.h"
#include "renut_engine/gpu/banjo_renut_deko3d.h"
#include "renut_engine/gpu/overlay/app_integration.h"
#if defined(OD_SHADERS_CONSOLE)
#include "shaders/od_shaders_console.h"
#endif

#if defined(__SWITCH__)
extern "C" void RexSwitchApmCpuBoost(int mode);
#endif

REXCVAR_DEFINE_BOOL(od_verify_files, true, "OpDarkness",
                    "Premier lancement : chaque fichier du jeu comparé à celui du disque (taille et SHA-256), avec un écran et le temps "
                    "restant ; files_checked.txt, à côté du .nro, dit que c'est fait (l'effacer refait le contrôle)");
REXCVAR_DEFINE_BOOL(od_precompile_variants, true, "OpDarkness",
                    "Avant le jeu : les variantes de shaders de la liste des pipelines (pipeline_list.bin) qui manquent au cache sont "
                    "compilées, derrière un écran, au lieu de l'être pendant la partie");

namespace opdarkness::demarrage {
namespace {

// Le processeur à sa fréquence de chargement pendant l'attente (le GPU n'a que l'écran à dessiner).
struct Boost {
#if defined(__SWITCH__)
  Boost() { RexSwitchApmCpuBoost(1); }
  ~Boost() { RexSwitchApmCpuBoost(0); }
#endif
};

void ControlerLesFichiers(const std::filesystem::path& racine, rex::ui::ImGuiDrawer* imgui, const std::function<void()>& presenter) {
  if (!REXCVAR_GET(od_verify_files)) return;
  fichiers::Controle controle(racine, rex::filesystem::GetExecutableFolder() / "files_checked.txt");
  if (!controle.Utile()) return;
  fichiers::Probleme probleme;
  ecran::Derriere(
      "Checking the game files (first launch only)", "This can take a few minutes. Please do not turn the console off.",
      [&](const ecran::Progres& dire) {
        const Boost boost;
        probleme = controle.Lancer([&](uint64_t fait, uint64_t total, const char* nom) {
          dire(int(1000 * fait / std::max<uint64_t>(total, 1)), nom);
        });
      },
      imgui, presenter);
  rex::FlushLogging();  // la liste entière est dans le journal même si le joueur quitte à la fenêtre
  fichiers::Montrer(probleme);
}

void PreparerLesShaders(rex::ui::ImGuiDrawer* imgui, const std::function<void()>& presenter) {
  if (!REXCVAR_GET(od_precompile_variants)) return;
  const auto debut = std::chrono::steady_clock::now();
  size_t total = 0, construits = 0;
  // L'écran seulement après un quart de seconde : un démarrage où tout est prêt ne montre rien.
  ecran::Derriere(
      "Preparing the shaders", "Done once after an update, then a few seconds. Please do not turn the console off.",
      [&](const ecran::Progres& dire) {
        const Boost boost;
        construits = renut::gpu::PrecompileListedPipelines([&](size_t fait, size_t n) {
          total = n;
          const std::string etape = fait % 16 == 0 || fait == n ? fmt::format("{} of {}", fait, n) : std::string();
          dire(int(1000 * fait / std::max<size_t>(n, 1)), etape.empty() ? nullptr : etape.c_str());
        });
#if defined(__SWITCH__)
        banjo::renut_gpu::deko3d::SaveShaderCache();
#endif
      },
      imgui, presenter, 250);
#if defined(__SWITCH__)
  const std::string detail = banjo::renut_gpu::deko3d::Report();
#else
  const std::string detail;
#endif
  REXLOG_INFO("[démarrage] {} pipelines sur {} de la liste préparés avec leurs variantes en {:.1f} s ; {}", construits, total,
              std::chrono::duration<double>(std::chrono::steady_clock::now() - debut).count(), detail);
}

}  // namespace

bool FichiersEnPlace([[maybe_unused]] const std::filesystem::path& racine) {
#if defined(__SWITCH__)
  const auto probleme = fichiers::Regarder(racine.empty() ? rex::filesystem::GetExecutableFolder() / "game_root" : racine);
  fichiers::Montrer(probleme);
  return !probleme.fatal;
#else
  return true;
#endif
}

void AvantLeMoteur(const std::filesystem::path& racine) {
  boutons::Preparer(racine);
#if defined(OD_SHADERS_CONSOLE)
  shaders_console::AvantLeMoteur();
#endif
}

void AvantLeJeu([[maybe_unused]] const uint8_t* image, [[maybe_unused]] size_t taille_image, const std::filesystem::path& racine,
                rex::ui::ImGuiDrawer* imgui, const std::function<void()>& presenter) {
  ControlerLesFichiers(racine, imgui, presenter);
#if defined(OD_SHADERS_CONSOLE)
  if (imgui && image) shaders_console::Installer(image, taille_image, racine, imgui, presenter);
#endif
  if (imgui) PreparerLesShaders(imgui, presenter);
}

}  // namespace opdarkness::demarrage
