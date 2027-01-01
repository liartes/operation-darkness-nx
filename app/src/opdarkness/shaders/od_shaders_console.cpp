// Voir od_shaders_console.h.
#include "od_shaders_console.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

#include <fmt/format.h>
#include <switch.h>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>

#include "od_chaine_deko3d.h"
#include "od_installation.h"
#include "od_marque.h"
#include "od_paquet.h"
#include "opdarkness/od_ecran.h"
#include "renut_engine/gpu/banjo_renut_deko3d.h"
#include "renut_engine/gpu/banjo_renut_tuning.h"
#include "renut_engine/gpu/render/pipeline.h"
#include "renut_engine/gpu/render/shader_library.h"

extern "C" void RexSwitchApmCpuBoost(int mode);

REXCVAR_DEFINE_STRING(od_install_shaders, "auto", "OpDarkness",
                      "Les shaders du jeu faits par la console depuis les fichiers du joueur (deko3d_glsl.bin à côté du .nro) : « auto », "
                      "quand il n'y en a pas et que le .nro n'en contient pas ; « toujours », refaits à chaque lancement ; « non »")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(od_install_variants, true, "OpDarkness",
                    "Après l'installation : la variante passe-partout de chaque shader compilée tout de suite (cinq à six minutes), au lieu "
                    "d'arrêter le jeu au premier dessin qui la demande")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(od_shaders_in_play, true, "OpDarkness",
                    "Les shaders absents du paquet, vus pendant la partie, traduits sur un fil de fond, puis ajoutés au paquet au lancement "
                    "suivant (shader_capture/)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DECLARE(std::string, renut_shader_capture_dir);
REXCVAR_DECLARE(std::string, renut_deko3d_files_folder);

namespace opdarkness::shaders_console {
namespace {

using Horloge = std::chrono::steady_clock;
double Depuis(Horloge::time_point t) { return std::chrono::duration<double>(Horloge::now() - t).count(); }

struct Boost {
  Boost() { RexSwitchApmCpuBoost(1); }
  ~Boost() { RexSwitchApmCpuBoost(0); }
};

// Là où le moteur le cherche (banjo_renut_deko3d.cpp, DekoFile).
std::filesystem::path Paquet() {
  const std::string dossier = REXCVAR_GET(renut_deko3d_files_folder);
  return banjo::renut_gpu::NextToExecutable(dossier.empty() ? "deko3d_glsl.bin" : dossier + "/deko3d_glsl.bin");
}
std::filesystem::path Captures() { return banjo::renut_gpu::NextToExecutable(REXCVAR_GET(renut_shader_capture_dir)); }

bool Utile() {
  const std::string mode = REXCVAR_GET(od_install_shaders);
  return mode == "toujours" || (mode == "auto" && g_shaderCacheEntryCount == 0);
}

ShaderCacheEntry Fiche(uint64_t empreinte, const xenosrecomp_renut::Shader& s) {
  ShaderCacheEntry e{};
  e.hash = empreinte;
  e.specConstantsMask = s.spec_constants_mask;
  e.vertexFetchMemoryMask = s.vertex_fetch_memory_mask;
  e.textureFetchMask = s.texture_fetch_mask;
  std::copy(std::begin(s.mem_export_constants), std::end(s.mem_export_constants), e.memExportConstants);
  std::copy(std::begin(s.float_constants), std::end(s.float_constants), e.floatConstants);
  e.vertexInputCount = uint32_t(s.entrees.size());
  e.literalCount = uint32_t(s.literaux.size());
  e.shaderFlags = s.shader_flags;
  return e;
}

// --- pendant la partie
struct Demande {
  std::vector<uint8_t> conteneur;
  uint64_t empreinte;
};
struct EnPartie {
  std::mutex verrou;
  std::condition_variable reveil;
  std::deque<Demande> file;
  bool lance = false;
} g_en_partie;

void Traduire(const Demande& d) {
  const auto t = Horloge::now();
  chaine_deko3d::Resultat r;
  chaine_deko3d::TraduireGlsl(d.conteneur.data(), r);
  if (!r.ok) {
    REXLOG_ERROR("[shaders] {:016X}, absent du paquet : échec à l'étape {} : {}", d.empreinte, r.etape, r.erreur.substr(0, 300));
    return;
  }
  const double traduction = Depuis(t);
  uint32_t booleens[8];
  paquet::Booleens(r.glsl, booleens);
  banjo::renut_gpu::deko3d::AddRuntimeGlsl(d.empreinte, r.shader.pixel, r.glsl, booleens);
  // uam d'abord : sinon le fil de dessin s'arrête pour cette variante dès que le shader est annoncé.
  bool compilee = false;
  const bool ok = banjo::renut_gpu::deko3d::PrepareDefaultVariant(d.empreinte, &compilee);
  std::vector<ShaderVertexInput> entrees;
  std::vector<ShaderLiteral> litteraux;
  for (const auto& v : r.shader.entrees)
    entrees.push_back({v.usage, v.usage_index, v.fetch_index, v.format, v.flags, v.stride_dwords, v.offset_dwords});
  for (const auto& l : r.shader.literaux) litteraux.push_back({l[0], {l[1], l[2], l[3], l[4]}});
  renut::gpu::AddRuntimeShaderEntry(Fiche(d.empreinte, r.shader), entrees.data(), litteraux.data());
  renut::gpu::RuntimeShaderReady(d.empreinte);
  REXLOG_INFO("[shaders] {}_{:016X}, absent du paquet : traduit en {:.2f} s, uam {} en {:.2f} s", r.shader.pixel ? "ps" : "vs", d.empreinte,
              traduction, !ok ? "EN ÉCHEC" : compilee ? "compilé" : "du cache", Depuis(t) - traduction);
}

void Fil() {
  banjo::renut_gpu::NameHostThread("od shaders");
  // La place et la priorité du fil d'uam (plume, compileWorker) : un travail de même nature.
  if (void (*placer)() = banjo::renut_gpu::Deko3DCompileThreadPlacer())
    placer();
  else if (const int coeur = banjo::renut_gpu::Deko3DCompileCore(); coeur >= 0)
    svcSetThreadCoreMask(CUR_THREAD_HANDLE, coeur, 1u << coeur);
  if (const int priorite = banjo::renut_gpu::Deko3DCompilePriority(); priorite > 0) svcSetThreadPriority(CUR_THREAD_HANDLE, u32(priorite));
  chaine_deko3d::InitialiserGlslang();
  for (;;) {
    Demande d;
    {
      std::unique_lock<std::mutex> l(g_en_partie.verrou);
      g_en_partie.reveil.wait(l, [] { return !g_en_partie.file.empty(); });
      d = std::move(g_en_partie.file.front());
      g_en_partie.file.pop_front();
    }
    Traduire(d);
  }
}

void Manquant(const uint8_t* conteneur, size_t taille, bool, uint64_t empreinte) {
  std::lock_guard<std::mutex> l(g_en_partie.verrou);
  // Grande pile : glslang et SPIRV-Tools récursent profondément.
  if (!g_en_partie.lance) g_en_partie.lance = banjo::renut_gpu::StartLongLivedThread(&Fil, 8u << 20, true);
  if (!g_en_partie.lance) return;
  g_en_partie.file.push_back({std::vector<uint8_t>(conteneur, conteneur + taille), empreinte});
  g_en_partie.reveil.notify_one();
}

// --- après l'installation
void PreparerLesVariantes(const std::filesystem::path& chemin, const ecran::Progres& dire) {
  std::vector<paquet::Element> elements;
  if (!paquet::Lire(chemin, elements)) return;
  const auto t = Horloge::now();
  // Les petits d'abord ; la durée d'uam suit à peu près le carré de la taille du texte (relevé sur les 176 shaders).
  std::sort(elements.begin(), elements.end(), [](const auto& a, const auto& b) { return a.taille < b.taille; });
  const auto poids = [](const paquet::Element& e) { return 1e9 + double(e.taille) * e.taille; };
  double total = 0, fait = 0;
  for (const auto& e : elements) total += poids(e);
  size_t n = 0, compiles = 0, echecs = 0;
  for (const auto& e : elements) {
    dire(int(1000 * fait / total), fmt::format("{} of {}", ++n, elements.size()).c_str());
    bool compile = false;
    if (!banjo::renut_gpu::deko3d::PrepareDefaultVariant(e.empreinte, &compile)) ++echecs;
    compiles += compile;
    fait += poids(e);
  }
  banjo::renut_gpu::deko3d::SaveShaderCache();
  REXLOG_INFO("[shaders] variantes passe-partout : {} compilées sur {} shaders, {} en échec, en {:.1f} s", compiles, elements.size(), echecs,
              Depuis(t));
}

void Dire(const char* quoi, const installation::Bilan& b) {
  REXLOG_INFO("[shaders] {} : {}, {} shaders dont {} nouveaux, {} échecs ; {} fichiers lus, {} illisibles ; recherche {:.1f} s, traduction "
              "{:.1f} s, écriture {:.2f} s ; {} Ko ; mémoire des fils : {} Mo au plus, {} gardés", quoi, b.ok ? "fait" : "ÉCHEC", b.shaders, b.nouveaux, b.echecs, b.fichiers, b.illisibles,
              b.ms_recherche / 1000, b.ms_traduction / 1000, b.ms_ecriture / 1000, b.octets >> 10, b.zones * 16, b.zones_gardees * 16);
  if (!b.erreurs.empty()) REXLOG_ERROR("[shaders] {}", b.erreurs);
}

}  // namespace

void AvantLeMoteur() {
  if (REXCVAR_GET(od_shaders_in_play)) renut::gpu::SetMissingShaderHandler(&Manquant);
  if (!Utile()) return;
  if (REXCVAR_GET(od_install_shaders) == "toujours") {
    // Mis de côté avant que le moteur ne le lise : Installer refait tout.
    std::error_code ec;
    std::filesystem::rename(Paquet(), Paquet().string() + ".avant", ec);
    return;
  }
  const Boost boost;
  const auto b = installation::Completer(Captures(), Paquet(), {});
  if (b.nouveaux || b.echecs) Dire("shaders manquants vus lors des parties d'avant", b);
}

void Installer(const uint8_t* image, size_t taille_image, const std::filesystem::path& racine, rex::ui::ImGuiDrawer* imgui,
               const std::function<void()>& presenter) {
  if (!Utile() || banjo::renut_gpu::deko3d::PackageAvailable()) return;
  const auto chemin = Paquet();
  installation::Bilan b;
  ecran::Derriere(
      "Preparing the game's shaders (first launch only)", "This takes a few minutes. Please do not turn the console off.",
      [&](const ecran::Progres& dire) {
        const Boost boost;
        b = installation::Installer(image, taille_image, racine, Captures(), chemin, {}, dire);
      },
      imgui, presenter);
  Dire("installation", b);
  if (!b.ok || !banjo::renut_gpu::deko3d::ReloadInstalledPackage()) {
    REXLOG_ERROR("[shaders] pas de shaders : {} illisible ou non écrit", chemin.string());
    return;
  }
  renut::gpu::ReloadShaderTable();
  if (REXCVAR_GET(od_install_variants)) {
    ecran::Derriere(
        "Compiling the shaders for the Switch (first launch only)", "This takes a few minutes. Please do not turn the console off.",
        [&](const ecran::Progres& dire) {
          const Boost boost;
          PreparerLesVariantes(chemin, dire);
        },
        imgui, presenter);
  }
  // La liste des pipelines d'avant (paquet refait après une mise à jour) : ses shaders manquaient quand le moteur l'a lue.
  renut::gpu::StartPipelinePrebuild();
}

}  // namespace opdarkness::shaders_console
