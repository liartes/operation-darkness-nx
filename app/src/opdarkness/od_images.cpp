// opdarkness - captures à des images exactes (essais) : --od_captures_images="1200,1400,12200-12260" écrit l'image présentée par
// ces appels de D3DDevice_Swap, en PPM (P6, taille entière), dans <od_captures_dossier>/i<image>.ppm. La capture est demandée
// avant l'affichage de l'image, et c'est cet affichage qui la sert (renut::gpu::CaptureFrame) : pas de pause, pas de décalage.
//
// Même usage que od_pause_images et tools/captures_images.sh de la 1.0.0 : deux versions comparées aux mêmes images, avec un
// rejeu d'entrées (--od_rejouer) et une vblank par image (--od_vblank_par_image). La 1.0.0 arrêtée à l'image n + 1 montre l'image n.

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>

#include "od_images.h"
#include "renut_engine/gpu/banjo_renut_capture.h"

REXCVAR_DEFINE_STRING(od_captures_images, "", "OpDarkness",
                      "Essais : images du jeu (numéros de D3DDevice_Swap, ou plages a-b, séparés par des virgules) à capturer en PPM")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_STRING(od_captures_dossier, "captures", "OpDarkness",
                      "Dossier des captures de od_captures_images (relatif : à côté de l'exécutable)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

extern std::atomic<uint64_t> g_banjo_game_frames;  // katamari_keys.cpp

namespace opdarkness {
namespace {

struct Plage {
  uint64_t debut, fin;
};

const std::vector<Plage>& Plages() {
  static const std::vector<Plage> plages = [] {
    std::vector<Plage> v;
    const std::string liste = REXCVAR_GET(od_captures_images);
    for (size_t i = 0; i < liste.size();) {
      size_t j = liste.find(',', i);
      if (j == std::string::npos) j = liste.size();
      const std::string e = liste.substr(i, j - i);
      if (const size_t t = e.find('-'); t != std::string::npos)
        v.push_back({std::stoull(e.substr(0, t)), std::stoull(e.substr(t + 1))});
      else if (!e.empty())
        v.push_back({std::stoull(e), std::stoull(e)});
      i = j + 1;
    }
    return v;
  }();
  return plages;
}

void Ecrire(uint64_t n, const rex::ui::RawImage& image) {
  const std::filesystem::path dossier{std::string(REXCVAR_GET(od_captures_dossier))};
  const auto chemin = (dossier.is_relative() ? rex::filesystem::GetExecutableFolder() / dossier : dossier);
  std::error_code ec;
  std::filesystem::create_directories(chemin, ec);
  std::vector<uint8_t> rgb(size_t(image.width) * image.height * 3);
  for (uint32_t y = 0; y < image.height; ++y) {
    const uint8_t* ligne = image.data.data() + size_t(y) * image.stride;
    uint8_t* q = &rgb[size_t(y) * image.width * 3];
    for (uint32_t x = 0; x < image.width; ++x, ligne += 4, q += 3) {
      q[0] = ligne[0];
      q[1] = ligne[1];
      q[2] = ligne[2];
    }
  }
  const std::string nom = (chemin / ("i" + std::to_string(n) + ".ppm")).string();
  std::FILE* f = std::fopen(nom.c_str(), "wb");
  if (!f) {
    REXLOG_WARN("[captures] écriture de {} impossible", nom);
    return;
  }
  std::fprintf(f, "P6\n%u %u\n255\n", image.width, image.height);
  std::fwrite(rgb.data(), 1, rgb.size(), f);
  std::fclose(f);
}

}  // namespace

uint64_t ImagesPresentees() { return g_banjo_game_frames.load(std::memory_order_relaxed); }

void AuSwap(uint64_t image) {
  const auto& plages = Plages();
  if (plages.empty()) [[likely]] return;
  bool voulue = false;
  for (const Plage& p : plages) voulue |= image >= p.debut && image <= p.fin;
  if (!voulue) return;
  // Le fil qui dessine est aussi celui qui affiche (renut_direct) : la demande vient d'un autre fil, et doit être posée avant
  // l'affichage de cette image. CaptureFrame la pose dès son entrée : quelques millisecondes suffisent. Un seul fil, jamais arrêté :
  // std::thread::detach n'existe pas sur la Switch (exception, arrêt du jeu).
  struct Atelier {
    std::mutex verrou;
    std::condition_variable signal;
    uint64_t demande = 0;  // image à capturer, 0 : rien ; sous le verrou
    bool en_cours = false;
  };
  static Atelier& a = *new Atelier;
  [[maybe_unused]] static std::thread& fil = *new std::thread([] {
    for (;;) {
      std::unique_lock l(a.verrou);
      a.signal.wait(l, [] { return a.demande != 0; });
      const uint64_t n = std::exchange(a.demande, 0);
      a.en_cours = true;
      l.unlock();
      a.signal.notify_all();
      rex::ui::RawImage vue;
      if (renut::gpu::CaptureFrame(vue, 3000) && vue.width && vue.height)
        Ecrire(n, vue);
      else
        REXLOG_WARN("[captures] image {} : pas d'image", n);
      l.lock();
      a.en_cours = false;
      l.unlock();
      a.signal.notify_all();
    }
  });
  std::unique_lock l(a.verrou);
  a.signal.wait(l, [] { return !a.en_cours && a.demande == 0; });
  a.demande = image;
  a.signal.notify_all();
  a.signal.wait(l, [] { return a.demande == 0; });
  l.unlock();
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
}

}  // namespace opdarkness
