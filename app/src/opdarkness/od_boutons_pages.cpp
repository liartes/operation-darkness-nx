// opdarkness - les boutons dessinés dans les pages du tutoriel (docs/opdarkness-boutons.md, « Les pages du tutoriel »).
//
// Ces images (event/tutorial_*.cel) sont compressées par un codec de la Xbox 360 (« PTC+MSHM ») que le jeu décode lui-même :
//   sub_823A0400(image, octets par ligne, largeur, hauteur, format, rectangle, source, taille), 0 : réussi (XGPTCDecompressSurface) ;
//   appelée par sub_8232D208 entre le verrouillage et le déverrouillage de la texture.
// La retouche passe juste après le décodage, donc avant que le rendu lise la texture.

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc.h>
#include <rex/runtime.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "od_boutons.h"
#include "od_boutons_dessin.h"

#if !defined(__SWITCH__)
REXCVAR_DEFINE_STRING(od_ptc_extraire, "", "OpDarkness",
                      "Essais (PC) : toutes les images PTC du jeu décodées par le jeu lui-même et écrites en PPM dans ce dossier, peu après le démarrage");
#endif

#if !defined(__SWITCH__)
namespace {

uint32_t L32(const uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, base + a, 4);
  return __builtin_bswap32(v);
}

}  // namespace

REX_EXTERN(sub_823A07C0);
REX_EXTERN(sub_823A0400);

void opdarkness::boutons::ExtraireLesImages(const PPCContext& ctx, uint8_t* base) {
  static std::once_flag une_fois;
  const std::string sortie = REXCVAR_GET(od_ptc_extraire);
  if (sortie.empty()) return;
  std::call_once(une_fois, [&] {
    namespace fs = std::filesystem;
    const fs::path racine = REXCVAR_GET(game_data_root);
    auto* memoire = rex::system::kernel_state()->memory();
    const uint32_t tete = memoire->SystemHeapAlloc(64), source = memoire->SystemHeapAlloc(4 << 20, 0x1000), image = memoire->SystemHeapAlloc(8 << 20, 0x1000);
    int bonnes = 0, ratees = 0;
    for (const auto& e : fs::recursive_directory_iterator(racine)) {
      const std::string rel = e.path().lexically_relative(racine).generic_string();
      if (!e.is_regular_file() || rel.starts_with("MOVIE") || rel.starts_with("XACT") || e.file_size() > (4u << 20)) continue;
      std::ifstream f(e.path(), std::ios::binary);
      const std::string d{std::istreambuf_iterator<char>(f), {}};
      int rang = 0;
      for (size_t o = d.find("PTC+MSHM"); o != std::string::npos; o = d.find("PTC+MSHM", o + 8), ++rang) {
        std::memcpy(base + source, d.data() + o, d.size() - o);
        PPCContext c = ctx;
        c.r3.u64 = source, c.r4.u64 = d.size() - o, c.r5.u64 = tete, c.r6.u64 = tete + 4, c.r7.u64 = tete + 8;
        sub_823A07C0(c, base);
        const uint32_t w = L32(base, tete), h = L32(base, tete + 4);
        if (c.r3.u32 || !w || !h || uint64_t(w) * h * 4 > (8u << 20)) { ++ratees; continue; }
        c = ctx;
        c.r3.u64 = image, c.r4.u64 = w * 4, c.r5.u64 = w, c.r6.u64 = h, c.r7.u64 = 0x18280086u, c.r8.u64 = 0, c.r9.u64 = source, c.r10.u64 = d.size() - o;
        sub_823A0400(c, base);
        if (c.r3.u32) { ++ratees; continue; }
        std::string nom = rel + (rang ? "#" + std::to_string(rang) : "") + ".ppm";
        for (char& x : nom) if (x == '/') x = '~';
        std::string p = "P6\n" + std::to_string(w) + " " + std::to_string(h) + "\n255\n";
        for (uint32_t i = 0; i < w * h; ++i) p.append(reinterpret_cast<const char*>(base + image + i * 4 + 1), 3);
        std::ofstream(fs::path(sortie) / nom, std::ios::binary) << p;
        ++bonnes;
      }
    }
    for (const uint32_t a : {tete, source, image}) memoire->SystemHeapFree(a);
    REXLOG_INFO("[boutons] images PTC extraites : {}, ratées : {}", bonnes, ratees);
    rex::FlushLogging();
  });
}
#endif

namespace {

// Place d'un pixel de 4 octets dans une surface rangée par tuiles, `large` pixels par ligne : XGAddress2DTiledOffset, la même formule que
// TiledOffset2D (renut_engine/gpu/render/texture_layout.cpp, dont l'en-tête demande plume), pour 4 octets par pixel.
uint32_t Tuile(uint32_t x, uint32_t y, uint32_t large) {
  const uint32_t tuile = ((x >> 5) + (y >> 5) * ((large + 31) >> 5)) << 8, petite = ((x & 7) + ((y << 2) & 0x18)) << 2;
  const uint32_t a = 2 * (tuile + (petite & ~0xFu)) + (petite & 0xF) + (((y >> 3) & 1) << 8) + ((y & 1) << 4);
  const uint32_t b = ((2 * ((x >> 3) + ((y >> 2) & 2))) & 6) + ((y >> 4) & 1);
  return ((b & 1) << 11) + (((a >> 6) & 7) << 8) + ((b & ~1u) << 5) + ((a & ~0x1FFu) << 3) + (a & 0x3F);
}

void Retoucher(uint8_t* base, uint32_t image, uint32_t ligne, uint32_t format, const std::vector<opdarkness::boutons::Collage>& collages) {
  using namespace opdarkness::boutons;
  // 4 octets par pixel, A R V B dans la mémoire du jeu (k_8_8_8_8, 8in32) ; bit 8 : rangés par tuiles de 32x32.
  if ((format & 0xFF) != 0x86) {
    REXLOG_WARN("[boutons] page du tutoriel au format {:08X} : boutons de la Xbox 360 gardés", format);
    return;
  }
  const bool tuiles = (format & 0x100) != 0;
  for (const Collage& c : collages) {
    uint8_t rvb[kCarre * kCarre * 3];
    const auto pixel = [&](int i) {
      const uint32_t x = uint32_t(c.x + i % kCarre), y = uint32_t(c.y + i / kCarre);
      return base + image + (tuiles ? Tuile(x, y, ligne / 4) : y * ligne + x * 4) + 1;
    };
    for (int i = 0; i < kCarre * kCarre; ++i) std::memcpy(&rvb[i * 3], pixel(i), 3);
    Coller(Planche(), c.bleu, rvb);
    for (int i = 0; i < kCarre * kCarre; ++i) std::memcpy(pixel(i), &rvb[i * 3], 3);
  }
  REXLOG_INFO("[boutons] page du tutoriel : {} bouton(s) de la Switch ({})", collages.size(), tuiles ? "tuiles" : "lignes");
}

}  // namespace

REX_EXTERN(__imp__sub_823A0400);
REX_HOOK_RAW(sub_823A0400) {
  using namespace opdarkness::boutons;
  const uint32_t image = ctx.r3.u32, ligne = ctx.r4.u32, format = ctx.r7.u32, source = ctx.r9.u32, taille = ctx.r10.u32;
  std::vector<Collage> collages;
  if (ctx.r5.u32 == 1280 && ctx.r6.u32 == 720 && ctx.r8.u32 == 0 && taille > 4096 && !Planche().empty())
    collages = Collages({base + source, taille});
  __imp__sub_823A0400(ctx, base);
  if (ctx.r3.u32 == 0 && !collages.empty()) Retoucher(base, image, ligne, format, collages);
}
