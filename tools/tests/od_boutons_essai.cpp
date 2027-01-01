// Les boutons redessinés, hors du jeu : od_boutons_essai <m08_ico1000a.cel> <police.ttf> <sortie.dds> [position | <page.cel> <page.ppm> <sortie.ppm>]
// g++ -std=c++20 -O2 -Iapp/src -Isdk/thirdparty/imgui tools/tests/od_boutons_essai.cpp app/src/opdarkness/od_boutons_dessin.cpp -o out/od_boutons_essai
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

#include "opdarkness/od_boutons_dessin.h"

static std::vector<uint8_t> Lire(const char* p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// od_boutons_essai textes <sop_0002_000.xzp> <List_2.bin> <sortie.xzp> <sortie.bin>
static int Textes(char** v) {
  auto xzp = Lire(v[2]), liste = Lire(v[3]);
  const auto a = xzp, b = liste;
  const int images = opdarkness::boutons::EcranTitre(xzp), phrases = opdarkness::boutons::Phrases(liste);
  std::printf("écran titre : %d images ; %d phrases ; tailles %s ; empreintes %016llx %016llx\n", images, phrases, xzp.size() == a.size() && liste.size() == b.size() ? "égales" : "DIFFÉRENTES",
              (unsigned long long)opdarkness::boutons::Empreinte(xzp), (unsigned long long)opdarkness::boutons::Empreinte(liste));
  std::ofstream(v[4], std::ios::binary).write(reinterpret_cast<const char*>(xzp.data()), std::streamsize(xzp.size()));
  std::ofstream(v[5], std::ios::binary).write(reinterpret_cast<const char*>(liste.data()), std::streamsize(liste.size()));
  // Fichiers abîmés ou autres : laissés tels quels, et aucune lecture hors du fichier (à compiler avec -fsanitize=address,undefined).
  int mauvais = 0;
  for (size_t coupe : {size_t(0), size_t(3), size_t(21), size_t(40), size_t(700), size_t(500000), a.size() - 1}) {
    auto c = a;
    c.resize(coupe);
    const auto d = c;
    mauvais += opdarkness::boutons::EcranTitre(c) != 0 || c != d;
  }
  for (size_t coupe : {size_t(0), size_t(7), size_t(8), size_t(2092), b.size() - 1}) {
    auto c = b;
    c.resize(coupe);
    const auto d = c;
    mauvais += opdarkness::boutons::Phrases(c) != 0 || c != d;
  }
  auto deux = xzp;
  mauvais += opdarkness::boutons::EcranTitre(deux) != 0 || deux != xzp;  // déjà refait : reconnu comme un autre
  std::printf("fichiers inattendus mal pris : %d\n", mauvais);
  return images == 5 && phrases == 3 && !mauvais ? 0 : 1;
}

int main(int n, char** v) {
  if (n == 6 && !std::strcmp(v[1], "textes")) return Textes(v);
  if (n < 4) return 2;
  auto cel = Lire(v[1]);
  const auto police = Lire(v[2]);
  const size_t taille = cel.size();
  const int blocs = opdarkness::boutons::Redessiner(cel, police, n == 5);
  std::printf("%d blocs changés, %zu octets, empreinte %016llx\n", blocs, cel.size(), (unsigned long long)opdarkness::boutons::Empreinte(cel));
  if (!blocs || cel.size() != taille) return 1;
  std::ofstream(v[3], std::ios::binary).write(reinterpret_cast<const char*>(&cel[556]), std::streamsize(cel.size() - 556));
  if (n > 6) {  // une page du tutoriel, décodée par le jeu (od_ptc_extraire)
    auto page = Lire(v[4]), ppm = Lire(v[5]);
    const size_t tete = ppm.size() - 1280 * 720 * 3, o = 48;
    for (const auto& c : opdarkness::boutons::Collages({&page[o], page.size() - o})) {
      std::vector<uint8_t> carre(32 * 32 * 3);
      for (int i = 0; i < 32 * 32 * 3; ++i) carre[i] = ppm[tete + size_t((c.y + i / 96) * 1280 + c.x) * 3 + i % 96];
      opdarkness::boutons::Coller(cel, c.bleu, carre);
      for (int i = 0; i < 32 * 32 * 3; ++i) ppm[tete + size_t((c.y + i / 96) * 1280 + c.x) * 3 + i % 96] = carre[i];
      std::printf("%d %d %s\n", c.x, c.y, c.bleu ? "X" : "A");
    }
    std::ofstream(v[6], std::ios::binary).write(reinterpret_cast<const char*>(ppm.data()), std::streamsize(ppm.size()));
  }
  auto autre = Lire(v[1]);
  autre[600] ^= 1;  // une autre planche : laissée telle quelle
  return opdarkness::boutons::Redessiner(autre, police, false) == 0 ? 0 : 1;
}
