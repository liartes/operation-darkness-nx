// opdarkness - expressions régulières aux règles du module `re` de Python, pour les passes du GLSL reprises des scripts de la
// base (od_passes_base.cpp) : la même recherche, le même ordre d'essai (retours en arrière), donc les mêmes prises que le script.
// std::regex ne convient pas sur la console : lente, et récursive par caractère (la pile des fils de traduction). Ici le motif
// est traduit une fois en instructions, exécutées avec une pile explicite.
//
// Reconnu : littéraux, . \d \w \s \b \B \n \t et \ devant un signe, [...] et [^...], ( ), (?: ), (?= ), (?! ), (?<= ), (?<! ) (largeur
// fixe), | * + ? {m} {m,n} et leurs formes paresseuses, \1 à \9, ^ et $ (Lignes : re.M). Texte ASCII. Un motif mal formé ou une forme
// non prévue arrête le programme (std::abort) : les motifs sont tous dans nos sources.
#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace opdarkness::motif {

inline constexpr size_t kRien = std::string_view::npos;
inline constexpr int kPrises = 16;  // groupes, le 0 compris

// Une prise : les bornes de chaque groupe dans le texte cherché (kRien : groupe absent).
struct Prise {
  std::string_view texte;
  std::array<size_t, kPrises> d, f;

  bool A(int g) const { return d[g] != kRien; }
  size_t Debut(int g = 0) const { return d[g]; }
  size_t Fin(int g = 0) const { return f[g]; }
  std::string_view operator[](int g) const { return A(g) ? texte.substr(d[g], f[g] - d[g]) : std::string_view(); }
  std::string S(int g) const { return std::string((*this)[g]); }
};

enum Options { kAucune = 0, kLignes = 1 };  // kLignes : re.M

class Motif {
 public:
  explicit Motif(std::string_view motif, int options = kAucune);

  bool Chercher(std::string_view texte, Prise& p, size_t de = 0) const;  // re.search (texte entier, à partir de `de`)
  bool Ici(std::string_view texte, Prise& p, size_t de = 0) const;       // re.match à `de`
  bool Entier(std::string_view texte, Prise& p) const;                   // re.fullmatch
  bool Dans(std::string_view texte) const { Prise p; return Chercher(texte, p); }
  bool EstEntier(std::string_view texte) const { Prise p; return Entier(texte, p); }
  std::vector<Prise> Toutes(std::string_view texte, size_t de = 0) const;  // re.finditer
  size_t Compter(std::string_view texte) const;                            // len(re.findall)

  // re.subn : `par(prise)` rend le texte de chaque prise ; `max` 0 : toutes.
  template <typename F>
  std::string Remplacer(std::string_view texte, F&& par, size_t* faits = nullptr, size_t max = 0) const {
    std::string sortie;
    size_t i = 0, n = 0, de = 0;
    Prise p;
    while ((max == 0 || n < max) && Suivante(texte, p, de)) {
      if (n == 0) sortie.reserve(texte.size() + texte.size() / 8);
      sortie.append(texte.substr(i, p.Debut() - i));
      sortie += par(static_cast<const Prise&>(p));
      i = p.Fin();
      ++n;
    }
    if (faits) *faits = n;
    if (n == 0) return std::string(texte);
    sortie.append(texte.substr(i));
    return sortie;
  }

 private:
  enum Op : uint8_t {
    kCar, kEns, kFois, kFoisParesseux, kFourche, kSaut, kMarque, kRenvoi, kDebutLigne, kFinLigne, kBord, kPasBord,
    kDevant, kPasDevant, kDerriere, kPasDerriere, kTrouve
  };
  struct Instr {
    Op op;
    uint8_t car = 0;
    int16_t suite = -1;   // kFois : caractère qui doit suivre, s'il n'y en a qu'un possible
    int32_t a = 0, b = 0; // cibles, ensemble, groupe, largeur
    uint32_t min = 0, max = 0;
  };
  struct Lecteur;
  using Ens = std::bitset<256>;

  bool Executer(std::string_view t, size_t de, Prise& p, size_t pc, bool entier) const;
  bool Suivante(std::string_view t, Prise& p, size_t& de) const;  // un pas de finditer / sub
  size_t Depart(std::string_view t, size_t de) const;             // premier endroit où un début est possible

  std::vector<Instr> code_;
  std::vector<Ens> ens_;
  int groupes_ = 1;
  bool lignes_ = false;
  bool debut_ligne_ = false;  // commence par ^ : on n'essaie qu'aux débuts de ligne
  std::string prefixe_;       // littéral par lequel tout commence
  bool a_premier_ = false;
  Ens premier_;               // sinon : premiers caractères possibles
};

}  // namespace opdarkness::motif
