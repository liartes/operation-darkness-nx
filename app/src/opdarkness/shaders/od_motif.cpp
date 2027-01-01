// opdarkness - expressions régulières aux règles de Python (od_motif.h).

#include "od_motif.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace opdarkness::motif {
namespace {

bool Mot(unsigned char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

bool Bord(std::string_view t, size_t i) {
  const bool avant = i > 0 && Mot(static_cast<unsigned char>(t[i - 1]));
  const bool apres = i < t.size() && Mot(static_cast<unsigned char>(t[i]));
  return avant != apres;
}

[[noreturn]] void Mauvais(std::string_view motif, const char* quoi) {
  std::fprintf(stderr, "od_motif : %s dans « %.*s »\n", quoi, int(motif.size()), motif.data());
  std::abort();
}

}  // namespace

// Le motif en arbre, puis en instructions.
struct Motif::Lecteur {
  struct Noeud {
    enum Genre { kVide, kUn, kSuite, kChoix, kGroupe, kRepete, kRenvoi, kBut, kRegard } genre = kVide;
    Ens ens;               // kUn
    std::vector<Noeud> n;  // enfants
    int groupe = 0;        // kGroupe (0 : sans prise), kRenvoi
    uint32_t min = 0, max = 0;
    bool paresseux = false;
    Op but = kTrouve;  // kBut : l'instruction ; kRegard : kDevant...
  };

  std::string_view m;
  size_t i = 0;
  Motif& r;

  Lecteur(std::string_view motif, Motif& cible) : m(motif), r(cible) {}

  static constexpr uint32_t kSansFin = 0xFFFFFFFFu;

  static Ens Classe(char c, bool& ok) {
    Ens e;
    ok = true;
    switch (c) {
      case 'd': for (int k = '0'; k <= '9'; ++k) e.set(k); return e;
      case 'w': for (int k = 0; k < 256; ++k) if (Mot(static_cast<unsigned char>(k))) e.set(k); return e;
      case 's': for (char k : {' ', '\t', '\n', '\r', '\v', '\f'}) e.set(static_cast<unsigned char>(k)); return e;
      case 'D': case 'W': case 'S': {
        bool o;
        return ~Classe(char(c + 32), o);
      }
      default: ok = false; return e;
    }
  }

  static char Signe(char c) { return c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c; }

  static Noeud Un(char c) {
    Noeud n;
    n.genre = Noeud::kUn;
    n.ens.set(static_cast<unsigned char>(c));
    return n;
  }

  Noeud Choix() {
    Noeud c;
    c.genre = Noeud::kChoix;
    c.n.push_back(Suite());
    while (i < m.size() && m[i] == '|') {
      ++i;
      c.n.push_back(Suite());
    }
    if (c.n.size() == 1) return std::move(c.n[0]);
    return c;
  }

  Noeud Suite() {
    Noeud s;
    s.genre = Noeud::kSuite;
    while (i < m.size() && m[i] != '|' && m[i] != ')') s.n.push_back(Repete(Atome()));
    return s;
  }

  Noeud Repete(Noeud a) {
    while (i < m.size()) {
      uint32_t mini, maxi;
      if (m[i] == '*') mini = 0, maxi = kSansFin, ++i;
      else if (m[i] == '+') mini = 1, maxi = kSansFin, ++i;
      else if (m[i] == '?') mini = 0, maxi = 1, ++i;
      else if (m[i] == '{' && i + 1 < m.size() && m[i + 1] >= '0' && m[i + 1] <= '9') {
        ++i;
        mini = Nombre();
        maxi = mini;
        if (m[i] == ',') {
          ++i;
          maxi = m[i] == '}' ? kSansFin : Nombre();
        }
        if (m[i] != '}') Mauvais(m, "accolade");
        ++i;
      } else {
        return a;
      }
      Noeud n;
      n.genre = Noeud::kRepete;
      n.min = mini;
      n.max = maxi;
      if (i < m.size() && m[i] == '?') n.paresseux = true, ++i;
      n.n.push_back(std::move(a));
      a = std::move(n);
    }
    return a;
  }

  uint32_t Nombre() {
    uint32_t v = 0;
    while (i < m.size() && m[i] >= '0' && m[i] <= '9') v = v * 10 + uint32_t(m[i++] - '0');
    return v;
  }

  Noeud But(Op op) {
    Noeud n;
    n.genre = Noeud::kBut;
    n.but = op;
    return n;
  }

  Noeud Atome() {
    const char c = m[i++];
    if (c == '(') {
      Noeud g;
      g.genre = Noeud::kGroupe;
      const auto commence = [&](std::string_view s) {
        if (m.substr(i, s.size()) != s) return false;
        i += s.size();
        return true;
      };
      if (commence("?:")) {
      } else if (commence("?=")) g.genre = Noeud::kRegard, g.but = kDevant;
      else if (commence("?!")) g.genre = Noeud::kRegard, g.but = kPasDevant;
      else if (commence("?<=")) g.genre = Noeud::kRegard, g.but = kDerriere;
      else if (commence("?<!")) g.genre = Noeud::kRegard, g.but = kPasDerriere;
      else if (i < m.size() && m[i] == '?') Mauvais(m, "groupe non prévu");
      else {
        g.groupe = r.groupes_++;
        if (r.groupes_ > kPrises) Mauvais(m, "trop de groupes");
      }
      g.n.push_back(Choix());
      if (i >= m.size() || m[i] != ')') Mauvais(m, "parenthèse");
      ++i;
      return g;
    }
    if (c == '[') return Ensemble();
    if (c == '.') {
      Noeud n;
      n.genre = Noeud::kUn;
      n.ens.set();
      n.ens.reset('\n');
      return n;
    }
    if (c == '^') return But(kDebutLigne);
    if (c == '$') return But(kFinLigne);
    if (c == '\\') {
      if (i >= m.size()) Mauvais(m, "\\ final");
      const char e = m[i++];
      if (e == 'b') return But(kBord);
      if (e == 'B') return But(kPasBord);
      if (e >= '1' && e <= '9') {
        Noeud n;
        n.genre = Noeud::kRenvoi;
        n.groupe = e - '0';
        return n;
      }
      bool ok;
      const Ens k = Classe(e, ok);
      if (ok) {
        Noeud n;
        n.genre = Noeud::kUn;
        n.ens = k;
        return n;
      }
      if (Mot(static_cast<unsigned char>(e)) && e != 'n' && e != 't' && e != 'r' && e != '_') Mauvais(m, "échappement non prévu");
      return Un(Signe(e));
    }
    if (c == '*' || c == '+' || c == '?') Mauvais(m, "répétition de rien");
    return Un(c);
  }

  Noeud Ensemble() {
    Noeud n;
    n.genre = Noeud::kUn;
    bool non = false;
    if (i < m.size() && m[i] == '^') non = true, ++i;
    bool premier = true;
    while (true) {
      if (i >= m.size()) Mauvais(m, "crochet");
      char c = m[i++];
      if (c == ']' && !premier) break;
      premier = false;
      if (c == '\\') {
        const char e = m[i++];
        bool ok;
        const Ens k = Classe(e, ok);
        if (ok) {
          n.ens |= k;
          continue;
        }
        c = Signe(e);
      }
      if (i + 1 < m.size() && m[i] == '-' && m[i + 1] != ']') {
        char f = m[i + 1];
        i += 2;
        if (f == '\\') f = Signe(m[i++]);
        for (int k = static_cast<unsigned char>(c); k <= static_cast<unsigned char>(f); ++k) n.ens.set(k);
      } else {
        n.ens.set(static_cast<unsigned char>(c));
      }
    }
    if (non) n.ens = ~n.ens;
    return n;
  }

  // Largeur la plus petite d'un nœud, et si elle est fixe.
  static size_t Largeur(const Noeud& n, bool& fixe) {
    switch (n.genre) {
      case Noeud::kUn: return 1;
      case Noeud::kSuite: case Noeud::kGroupe: {
        size_t l = 0;
        for (const Noeud& e : n.n) l += Largeur(e, fixe);
        return l;
      }
      case Noeud::kChoix: {
        size_t l = Largeur(n.n[0], fixe);
        for (const Noeud& e : n.n) {
          const size_t x = Largeur(e, fixe);
          if (x != l) fixe = false;
          if (x < l) l = x;
        }
        return l;
      }
      case Noeud::kRepete: {
        const size_t l = Largeur(n.n[0], fixe);
        if (n.min != n.max) fixe = false;
        return l * n.min;
      }
      case Noeud::kRenvoi: fixe = false; return 0;
      default: return 0;
    }
  }

  size_t Ajouter(Instr x) {
    r.code_.push_back(x);
    return r.code_.size() - 1;
  }

  int32_t IndiceEns(const Ens& e) {
    for (size_t k = 0; k < r.ens_.size(); ++k)
      if (r.ens_[k] == e) return int32_t(k);
    r.ens_.push_back(e);
    return int32_t(r.ens_.size() - 1);
  }

  void Emettre(const Noeud& n) {
    switch (n.genre) {
      case Noeud::kVide: break;
      case Noeud::kUn: {
        Instr x{kEns};
        if (n.ens.count() == 1) {
          x.op = kCar;
          for (int k = 0; k < 256; ++k)
            if (n.ens[k]) x.car = uint8_t(k);
        } else {
          x.a = IndiceEns(n.ens);
        }
        Ajouter(x);
        break;
      }
      case Noeud::kSuite:
        for (const Noeud& e : n.n) Emettre(e);
        break;
      case Noeud::kChoix: {
        std::vector<size_t> sorties;
        for (size_t k = 0; k < n.n.size(); ++k) {
          if (k + 1 == n.n.size()) {
            Emettre(n.n[k]);
            break;
          }
          const size_t f = Ajouter({kFourche});
          r.code_[f].a = int32_t(f + 1);
          Emettre(n.n[k]);
          sorties.push_back(Ajouter({kSaut}));
          r.code_[f].b = int32_t(r.code_.size());
        }
        for (const size_t s : sorties) r.code_[s].a = int32_t(r.code_.size());
        break;
      }
      case Noeud::kGroupe:
        if (n.groupe) {
          Instr x{kMarque};
          x.a = 2 * n.groupe;
          Ajouter(x);
        }
        Emettre(n.n[0]);
        if (n.groupe) {
          Instr x{kMarque};
          x.a = 2 * n.groupe + 1;
          Ajouter(x);
        }
        break;
      case Noeud::kRepete: {
        const Noeud* e = &n.n[0];
        while (e->genre == Noeud::kGroupe && !e->groupe) e = &e->n[0];
        while (e->genre == Noeud::kSuite && e->n.size() == 1) e = &e->n[0];
        if (e->genre == Noeud::kUn) {
          Instr x{n.paresseux ? kFoisParesseux : kFois};
          x.a = IndiceEns(e->ens);
          x.min = n.min;
          x.max = n.max;
          Ajouter(x);
          break;
        }
        bool fixe = true;
        if (Largeur(n.n[0], fixe) == 0 && n.max == kSansFin) Mauvais(m, "répétition qui peut être vide");
        for (uint32_t k = 0; k < n.min; ++k) Emettre(n.n[0]);
        const auto fourche = [&](size_t f, size_t dedans, size_t apres) {
          r.code_[f].a = int32_t(n.paresseux ? apres : dedans);
          r.code_[f].b = int32_t(n.paresseux ? dedans : apres);
        };
        if (n.max == kSansFin) {
          const size_t f = Ajouter({kFourche});
          Emettre(n.n[0]);
          Instr x{kSaut};
          x.a = int32_t(f);
          Ajouter(x);
          fourche(f, f + 1, r.code_.size());
        } else {
          std::vector<size_t> fs;
          for (uint32_t k = n.min; k < n.max; ++k) {
            fs.push_back(Ajouter({kFourche}));
            Emettre(n.n[0]);
          }
          for (const size_t f : fs) fourche(f, f + 1, r.code_.size());
        }
        break;
      }
      case Noeud::kRenvoi: {
        Instr x{kRenvoi};
        x.a = n.groupe;
        Ajouter(x);
        break;
      }
      case Noeud::kBut: Ajouter({n.but}); break;
      case Noeud::kRegard: {
        Instr x{n.but};
        if (n.but == kDerriere || n.but == kPasDerriere) {
          bool fixe = true;
          x.min = uint32_t(Largeur(n.n[0], fixe));
          if (!fixe) Mauvais(m, "regard en arrière de largeur variable");
        }
        const size_t k = Ajouter(x);
        Emettre(n.n[0]);
        Ajouter({kTrouve});
        r.code_[k].a = int32_t(r.code_.size());  // la suite du motif ; le regard commence à k + 1
        break;
      }
    }
  }

  // Premiers caractères possibles de code_[pc...] ; faux si la suite peut être vide ou n'est pas analysée.
  bool Premiers(size_t pc, Ens& e, int profondeur = 0) const {
    while (true) {
      const Instr& x = r.code_[pc];
      switch (x.op) {
        case kCar: e.set(x.car); return true;
        case kEns: e |= r.ens_[size_t(x.a)]; return true;
        case kFois: case kFoisParesseux:
          e |= r.ens_[size_t(x.a)];
          if (x.min) return true;
          ++pc;
          break;
        case kMarque: case kDebutLigne: case kFinLigne: case kBord: case kPasBord: ++pc; break;
        case kSaut: pc = size_t(x.a); break;
        case kDevant: case kPasDevant: case kDerriere: case kPasDerriere: pc = size_t(x.a); break;
        case kFourche:
          if (profondeur > 24) return false;
          return Premiers(size_t(x.a), e, profondeur + 1) && Premiers(size_t(x.b), e, profondeur + 1);
        default: return false;
      }
    }
  }
};

Motif::Motif(std::string_view motif, int options) : lignes_((options & kLignes) != 0) {
  Lecteur l(motif, *this);
  const auto arbre = l.Choix();
  if (l.i != motif.size()) Mauvais(motif, "parenthèse en trop");
  l.Emettre(arbre);
  code_.push_back({kTrouve});
  // Par où une prise peut commencer.
  debut_ligne_ = code_[0].op == kDebutLigne;
  for (size_t pc = 0; !debut_ligne_ && pc < code_.size(); ++pc) {
    if (code_[pc].op == kMarque) continue;
    if (code_[pc].op != kCar) break;
    prefixe_ += char(code_[pc].car);
  }
  if (prefixe_.size() < 2) prefixe_.clear();
  a_premier_ = l.Premiers(0, premier_);
  // Une répétition suivie d'un caractère précis : les autres longueurs ne sont pas essayées.
  for (size_t pc = 0; pc < code_.size(); ++pc) {
    if (code_[pc].op != kFois && code_[pc].op != kFoisParesseux) continue;
    size_t s = pc + 1;
    while (code_[s].op == kMarque) ++s;
    if (code_[s].op == kCar) code_[pc].suite = int16_t(code_[s].car);
  }
}

size_t Motif::Depart(std::string_view t, size_t de) const {
  if (debut_ligne_) {
    if (de == 0) return 0;
    if (!lignes_) return kRien;
    if (t[de - 1] == '\n') return de;
    const size_t k = t.find('\n', de);
    return k == kRien ? kRien : k + 1;
  }
  if (!prefixe_.empty()) return t.find(prefixe_, de);
  if (a_premier_) {
    while (de < t.size() && !premier_[static_cast<unsigned char>(t[de])]) ++de;
    return de < t.size() ? de : kRien;
  }
  return de;
}

bool Motif::Executer(std::string_view t, size_t de, Prise& p, size_t pc, bool entier) const {
  // Un choix à reprendre (pc, position), une marque à remettre, ou une répétition dont il reste des longueurs.
  struct Retour {
    int32_t pc;      // >= 0 : choix ; -1 : marque ; -2 : répétition gourmande ; -3 : paresseuse
    uint32_t quoi;   // marque, ou instruction de la répétition
    size_t pos, lim; // position ; borne
  };
  thread_local std::vector<Retour> pile_fil;
  std::vector<Retour>& pile = pile_fil;
  const size_t fond = pile.size();
  size_t pos = de;
  const char* const s = t.data();
  const size_t n = t.size();
  while (true) {
    const Instr& x = code_[pc];
    bool ok = true;
    switch (x.op) {
      case kCar:
        ok = pos < n && static_cast<unsigned char>(s[pos]) == x.car;
        if (ok) ++pos, ++pc;
        break;
      case kEns:
        ok = pos < n && ens_[size_t(x.a)][static_cast<unsigned char>(s[pos])];
        if (ok) ++pos, ++pc;
        break;
      case kFois: {
        const Ens& e = ens_[size_t(x.a)];
        size_t k = pos;
        const size_t lim = x.max >= n - pos ? n : pos + x.max;
        while (k < lim && e[static_cast<unsigned char>(s[k])]) ++k;
        if (k - pos < x.min) {
          ok = false;
          break;
        }
        const size_t bas = pos + x.min;
        if (x.suite >= 0)
          while (k > bas && !(k < n && static_cast<unsigned char>(s[k]) == x.suite)) --k;
        if (k > bas) pile.push_back({-2, uint32_t(pc), k, bas});
        pos = k;
        ++pc;
        break;
      }
      case kFoisParesseux: {
        const Ens& e = ens_[size_t(x.a)];
        size_t k = pos;
        while (ok && k - pos < x.min) {
          ok = k < n && e[static_cast<unsigned char>(s[k])];
          if (ok) ++k;
        }
        if (!ok) break;
        const size_t lim = x.max >= n - pos ? n : pos + x.max;
        if (k < lim) pile.push_back({-3, uint32_t(pc), k, lim});
        pos = k;
        ++pc;
        break;
      }
      case kFourche:
        pile.push_back({x.b, 0, pos, 0});
        pc = size_t(x.a);
        break;
      case kSaut: pc = size_t(x.a); break;
      case kMarque: {
        const int g = x.a >> 1;
        size_t& m = (x.a & 1) ? p.f[size_t(g)] : p.d[size_t(g)];
        pile.push_back({-1, uint32_t(x.a), m, 0});
        m = pos;
        ++pc;
        break;
      }
      case kRenvoi: {
        const size_t g = size_t(x.a);
        ok = p.d[g] != kRien && p.f[g] != kRien;
        if (!ok) break;
        const size_t l = p.f[g] - p.d[g];
        ok = l <= n - pos && std::memcmp(s + p.d[g], s + pos, l) == 0;
        if (ok) pos += l, ++pc;
        break;
      }
      case kDebutLigne:
        ok = pos == 0 || (lignes_ && s[pos - 1] == '\n');
        ++pc;
        break;
      case kFinLigne:
        ok = pos == n || (s[pos] == '\n' && (lignes_ || pos + 1 == n));
        ++pc;
        break;
      case kBord: ok = Bord(t, pos); ++pc; break;
      case kPasBord: ok = !Bord(t, pos); ++pc; break;
      case kDevant: case kPasDevant: case kDerriere: case kPasDerriere: {
        const bool arriere = x.op == kDerriere || x.op == kPasDerriere;
        const bool veut = x.op == kDevant || x.op == kDerriere;
        bool trouve = false;
        if (!arriere || pos >= x.min) {
          Prise q = p;
          trouve = Executer(t, arriere ? pos - x.min : pos, q, pc + 1, false);
        }
        ok = trouve == veut;
        pc = size_t(x.a);
        break;
      }
      case kTrouve:
        if (entier && pos != n) {
          ok = false;
          break;
        }
        p.f[0] = pos;
        pile.resize(fond);
        return true;
    }
    if (ok) continue;
    // Retour en arrière.
    while (true) {
      if (pile.size() == fond) return false;
      Retour& b = pile.back();
      if (b.pc >= 0) {
        pc = size_t(b.pc);
        pos = b.pos;
        pile.pop_back();
        break;
      }
      if (b.pc == -1) {
        const size_t g = b.quoi >> 1;
        ((b.quoi & 1) ? p.f[g] : p.d[g]) = b.pos;
        pile.pop_back();
        continue;
      }
      const Instr& y = code_[b.quoi];
      if (b.pc == -2) {  // une de moins
        size_t k = b.pos - 1;
        const size_t bas = b.lim;
        if (y.suite >= 0)
          while (k > bas && static_cast<unsigned char>(s[k]) != y.suite) --k;
        pc = b.quoi + 1;
        pos = k;
        if (k > bas) b.pos = k;
        else pile.pop_back();
        break;
      }
      // une de plus
      if (!ens_[size_t(y.a)][static_cast<unsigned char>(s[b.pos])]) {
        pile.pop_back();
        continue;
      }
      pos = b.pos + 1;
      pc = b.quoi + 1;
      if (pos < b.lim) b.pos = pos;
      else pile.pop_back();
      break;
    }
  }
}

bool Motif::Ici(std::string_view texte, Prise& p, size_t de) const {
  p.texte = texte;
  p.d.fill(kRien);
  p.f.fill(kRien);
  p.d[0] = de;
  return Executer(texte, de, p, 0, false);
}

bool Motif::Entier(std::string_view texte, Prise& p) const {
  p.texte = texte;
  p.d.fill(kRien);
  p.f.fill(kRien);
  p.d[0] = 0;
  return Executer(texte, 0, p, 0, true);
}

bool Motif::Chercher(std::string_view texte, Prise& p, size_t de) const {
  p.texte = texte;
  p.d.fill(kRien);
  p.f.fill(kRien);
  while (de <= texte.size()) {
    de = Depart(texte, de);
    if (de == kRien) return false;
    p.d[0] = de;
    if (Executer(texte, de, p, 0, false)) return true;
    ++de;
  }
  return false;
}

// Python 3.7+ : une prise vide peut suivre une prise non vide au même endroit ; aucun de nos motifs n'est vide.
bool Motif::Suivante(std::string_view t, Prise& p, size_t& de) const {
  if (de > t.size() || !Chercher(t, p, de)) return false;
  de = p.Fin() == p.Debut() ? p.Fin() + 1 : p.Fin();
  return true;
}

std::vector<Prise> Motif::Toutes(std::string_view texte, size_t de) const {
  std::vector<Prise> r;
  Prise p;
  while (Suivante(texte, p, de)) r.push_back(p);
  return r;
}

size_t Motif::Compter(std::string_view texte) const {
  size_t n = 0, de = 0;
  Prise p;
  while (Suivante(texte, p, de)) ++n;
  return n;
}

}  // namespace opdarkness::motif
