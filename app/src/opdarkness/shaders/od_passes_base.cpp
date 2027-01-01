// opdarkness - passes du GLSL final pour uam reprises de tools/deko3d_glsl_opt.py (la base) pour la traduction par la console :
// celles qui agissent sur les shaders du jeu et que ds2-nx n'avait pas portées (od_passes_glsl.cpp). Traduites ligne à ligne, avec les
// mêmes expressions régulières (od_motif.h) ; le script dit ce que fait chacune. Vérifié octet par octet contre lui par
// tools/od_chaine_verif.py. Les textes ajoutés aux shaders (déclarations, fonctions) sont ceux du script.
//
// Laissées, avec leur raison : clampcensus et expparts (constantes 1409 et 945, des essais, jamais données au jeu), expflat et expwin
// (l'écriture en mémoire est déjà mise à plat dans le HLSL, od_prep_glslang.cpp), et les passes sans effet sur les 176 shaders.

#include "od_passes_glsl.h"
#include "od_passes_interne.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <fmt/format.h>

#include "od_motif.h"

namespace opdarkness::passes_glsl {
namespace {

using interne::AvantMain;
using interne::CorpsMain;
using interne::Fermante;
using interne::InsertGlobals;
using motif::kLignes;
using motif::Motif;
using motif::Prise;
using sv = std::string_view;
constexpr size_t npos = std::string::npos;

bool Mot(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
bool Contient(const std::string& t, sv x) { return t.find(x) != npos; }

std::string Rogner(sv s) {
  static constexpr sv kBlancs = " \t\n\r\v\f";
  const size_t a = s.find_first_not_of(kBlancs);
  if (a == sv::npos) return {};
  return std::string(s.substr(a, s.find_last_not_of(kBlancs) + 1 - a));
}
std::string RognerFin(std::string s) {
  s.erase(s.find_last_not_of(" \t\n\r\v\f") + 1);
  return s;
}

// str.replace et str.count de Python.
std::string Remplacer(const std::string& t, sv de, sv par, size_t max = npos) {
  std::string s;
  size_t i = 0;
  for (size_t p; max > 0 && (p = t.find(de, i)) != npos; --max) {
    s.append(t, i, p - i);
    s += par;
    i = p + de.size();
  }
  s.append(t, i);
  return s;
}
size_t Compter(const std::string& t, sv x) {
  size_t n = 0;
  for (size_t p = t.find(x); p != npos; p = t.find(x, p + x.size())) ++n;
  return n;
}

// \bnom\b (nom : lettres, chiffres, _) à partir de `de`.
size_t MotEntier(const std::string& t, sv nom, size_t de = 0) {
  for (size_t p = t.find(nom, de); p != npos; p = t.find(nom, p + 1))
    if ((p == 0 || !Mot(t[p - 1])) && (p + nom.size() >= t.size() || !Mot(t[p + nom.size()]))) return p;
  return npos;
}
size_t CompterMots(const std::string& t, sv nom) {
  size_t n = 0;
  for (size_t p = MotEntier(t, nom); p != npos; p = MotEntier(t, nom, p + nom.size())) ++n;
  return n;
}
std::string RemplacerMot(const std::string& t, sv nom, sv par) {
  std::string s;
  size_t i = 0;
  for (size_t p; (p = MotEntier(t, nom, i)) != npos; i = p + nom.size()) {
    s.append(t, i, p - i);
    s += par;
  }
  s.append(t, i);
  return s;
}
// (?<![\w.])var(?![\w]) : une variable, ses composantes comprises.
bool VariableA(sv t, size_t p, sv var) {
  return (p == 0 || !(Mot(t[p - 1]) || t[p - 1] == '.')) && (p + var.size() >= t.size() || !Mot(t[p + var.size()]));
}

int Entier(sv s) { return int(std::strtoul(std::string(s).c_str(), nullptr, 10)); }
int Composante(sv c) { return int(sv("xyzw").find(c)); }

bool AGlPosition(const std::string& t) { return MotEntier(t, "gl_Position") != npos; }

std::string Constante(int n, sv defaut = "0u") {
  return fmt::format("#ifndef SPIRV_CROSS_CONSTANT_ID_{0}\n#define SPIRV_CROSS_CONSTANT_ID_{0} {1}\n#endif\n", n, defaut);
}
bool DeclareConstante(const std::string& t, int n) { return Contient(t, fmt::format("SPIRV_CROSS_CONSTANT_ID_{}", n)); }

template <class F>
std::string SurMain(const std::string& t, F&& f) {
  size_t a, b;
  if (!CorpsMain(t, a, b)) return t;
  return t.substr(0, a) + f(t.substr(a, b - a)) + t.substr(b);
}

// with_viva_round
std::string AvecVivaRound(const std::string& t) {
  if (DeclareConstante(t, 975)) return t;
  return InsertGlobals(t, Constante(975, "1u") + "const bool g_vivaRound = SPIRV_CROSS_CONSTANT_ID_975 != 0u;\n");
}
const std::string& DeclPlainFetch() {
  static const std::string s = Constante(926) + "const uint g_sasrtPlainFetch = SPIRV_CROSS_CONSTANT_ID_926;\n";
  return s;
}

// Les fonctions ajoutées aux shaders : copie de SUNV_FUNCS, _PWL_DEC_EXACT_FN, _PWL_ENC_EXACT_FN et _rawvin_helpers() du script.
const char* const kFonctionsSoleil = R"OD(bool g_dkSunBad = false;
float dk_sun_check(float n, float o) { g_dkSunBad = g_dkSunBad || floatBitsToUint(n) != floatBitsToUint(o); return o; }
vec2 dk_sun_check(vec2 n, vec2 o) { g_dkSunBad = g_dkSunBad || any(notEqual(floatBitsToUint(n), floatBitsToUint(o))); return o; }
vec3 dk_sun_check(vec3 n, vec3 o) { g_dkSunBad = g_dkSunBad || any(notEqual(floatBitsToUint(n), floatBitsToUint(o))); return o; }
uint dk_sun_check(uint n, uint o) { g_dkSunBad = g_dkSunBad || n != o; return o; }
int dk_sun_check(int n, int o) { g_dkSunBad = g_dkSunBad || n != o; return o; }
bool dk_sun_check(bool n, bool o) { g_dkSunBad = g_dkSunBad || n != o; return o; }
)OD";
const char* const kPwlLecture = R"OD(float dk_pwl_dec_exact(float v)
{
    float x = clamp(v, 0.0, 1.0);
    float x255 = x * 255.0;
    float t = max(max(x255, fma(x255, 2.0, -64.0)), max(fma(x255, 4.0, -256.0), fma(x255, 8.0, -1024.0)));
    float tr = dk_sel(t >= 512.0, trunc(t * 0.0078125), dk_sel(t >= 256.0, 1.0, 0.0));
    return (t + tr) * 0.000977517105638980865478515625;
}

)OD";
const char* const kPwlEcriture = R"OD(vec3 dk_pwl_enc_exact(vec3 v)
{
    vec3 t = clamp(v, vec3(0.0), vec3(1.0)) * 1024.0;
    vec3 r = min(min(t, fma(t, vec3(0.5), vec3(32.0))), min(fma(t, vec3(0.25), vec3(64.0)), fma(t, vec3(0.125), vec3(128.0))));
    return r * vec3(0.0039215688593685626983642578125);
}

)OD";
const char* const kRawVin = R"OD(uint dk_rw(uint i)
{
    uvec4 v = (i < 16u) ? ((i < 8u) ? ((i < 4u) ? dk_raw0 : dk_raw1) : ((i < 12u) ? dk_raw2 : dk_raw3)) : ((i < 24u) ? ((i < 20u) ? dk_raw4 : dk_raw5) : ((i < 28u) ? dk_raw6 : dk_raw7));
    uint k = i & 3u;
    return (k < 2u) ? ((k == 0u) ? v.x : v.y) : ((k == 2u) ? v.z : v.w);
}
vec4 dk_rn(vec4 x, float hi, float lo) { return fma(x, vec4(hi), x * lo); }
vec4 dk_vin(uint s)
{
    uint f = s & 255u, w = (s >> 8u) & 31u;
    uint a = dk_rw(w);
    vec4 r;
    if (f <= 4u)
    {
        r = vec4(uintBitsToFloat(a), (f > 1u) ? uintBitsToFloat(dk_rw((w + 1u) & 31u)) : 0.0, (f > 2u) ? uintBitsToFloat(dk_rw((w + 2u) & 31u)) : 0.0, (f > 3u) ? uintBitsToFloat(dk_rw((w + 3u) & 31u)) : 1.0);
    }
    else if (f <= 14u)
    {
        bool four = f >= 10u;
        uint k = four ? (f - 10u) : (f - 5u);
        uint b = four ? dk_rw((w + 1u) & 31u) : 0u;
        if (k == 0u)
        {
            r = vec4(unpackHalf2x16(a), unpackHalf2x16(b));
        }
        else
        {
            vec4 u = vec4(uvec4(a & 65535u, a >> 16u, b & 65535u, b >> 16u));
            vec4 i = vec4(ivec4(int(a << 16u) >> 16, int(a) >> 16, int(b << 16u) >> 16, int(b) >> 16));
            r = (k == 1u) ? dk_rn(u, 1.5259021893143654e-05, 3.552767888909125e-15) : (k == 2u) ? max(dk_rn(i, 3.0518509447574615e-05, 2.8422576792141996e-14), vec4(-1.0)) : (k == 3u) ? i : u;
        }
        if (!four)
        {
            r.z = 0.0;
            r.w = 1.0;
        }
    }
    else if (f <= 19u)
    {
        vec4 u = vec4(uvec4(a & 255u, (a >> 8u) & 255u, (a >> 16u) & 255u, a >> 24u));
        vec4 i = vec4(ivec4(int(a << 24u) >> 24, int(a << 16u) >> 24, int(a << 8u) >> 24, int(a) >> 24));
        r = (f == 15u || f == 19u) ? dk_rn(u, 0.003921568859368563, -2.319175823606301e-10) : (f == 16u) ? max(dk_rn(i, 0.007874015718698502, 2.9332994366804144e-11), vec4(-1.0)) : (f == 17u) ? i : u;
        if (f == 19u)
        {
            r = r.zyxw;
        }
    }
    else if (f == 20u || f == 23u)
    {
        vec4 u = vec4(uvec4(a & 1023u, (a >> 10u) & 1023u, (a >> 20u) & 1023u, a >> 30u));
        r = (f == 23u) ? u : vec4(dk_rn(u, 0.0009775171056389809, 9.103837475543664e-13).xyz, dk_rn(u, 0.3333333432674408, -9.934107758624577e-09).w);
    }
    else
    {
        vec4 i = vec4(ivec4(int(a << 22u) >> 22, int(a << 12u) >> 22, int(a << 2u) >> 22, int(a) >> 30));
        r = (f == 22u) ? i : max(vec4(dk_rn(i, 0.001956947147846222, 1.4580392448948487e-11).xyz, i.w), vec4(-1.0));
    }
    return r;
}
)OD";

}  // namespace

std::string ScaleCodes(const std::string& t) {
  static const Motif kChaine(
      R"(\((\w+) == 1u\) \? 0\.666666686534881591796875 : \(\(\1 == 2u\) \? 1\.5 : \(\(\1 == 3u\) \? 2\.0 : )"
      R"(\(\(\1 == 4u\) \? 3\.0 : \(\(\1 == 5u\) \? 4\.0 : \(\(\1 == 6u\) \? 6\.0 : )"
      R"(\(\(\1 == 7u\) \? 1\.33333337306976318359375 : 1\.0\)\)\)\)\)\))");
  return kChaine.Remplacer(t, [](const Prise& m) {
    const std::string x = m.S(1);
    std::string s = Remplacer(m.S(0), "((" + x + " == 4u) ? 3.0 :",
                              "((" + x + " == 4u) ? (float(g_UboShared.v[84u].w & 65535u) / 720.0) :");
    return Remplacer(s, "((" + x + " == 6u) ? 6.0 :", "((" + x + " == 6u) ? (float(g_UboShared.v[84u].w >> 16u) / 720.0) :");
  });
}

std::string Alpha(const std::string& t) {
  static constexpr sv kMot = "g_UboShared.v[34u].w";
  size_t a, b;
  if (!Contient(t, kMot) || !CorpsMain(t, a, b)) return t;
  return AvantMain(t.substr(0, a) + Remplacer(t.substr(a, b - a), kMot, "DK_ALPHA_FUNC") + t.substr(b),
                   Constante(903) + "const uint g_banjoAlphaFunc = SPIRV_CROSS_CONSTANT_ID_903;\n"
                   "#define DK_ALPHA_FUNC ((g_banjoAlphaFunc != 0u) ? (g_banjoAlphaFunc - 1u) : g_UboShared.v[34u].w)\n");
}

std::string Tess(const std::string& t) {
  static constexpr sv kMot = "g_UboShared.v[65u].x";
  size_t a, b;
  if (!Contient(t, kMot) || !CorpsMain(t, a, b)) return t;
  return AvantMain(t.substr(0, a) + Remplacer(t.substr(a, b - a), kMot, "DK_TESS_KIND") + t.substr(b),
                   Constante(904) + "const uint g_banjoTessKind = SPIRV_CROSS_CONSTANT_ID_904;\n"
                   "#define DK_TESS_KIND ((g_banjoTessKind != 0u) ? (g_banjoTessKind - 1u) : g_UboShared.v[65u].x)\n");
}

std::string BoneRow(const std::string& t) {
  static const Motif kLigne(R"(mix\(vec4\(0\.0\), (g_Ubo(?:Vertex|Pixel))\.v\[min\((_\d+), 255u\)\], bvec4\(\2 < 256u\)\))");
  std::set<std::string> blocs;
  std::string s = kLigne.Remplacer(t, [&](const Prise& m) {
    blocs.insert(m.S(1));
    return fmt::format("{}.v[min({}, 256u)]", m[1], m[2]);
  });
  for (const auto& bloc : blocs) {
    const Motif kTaille(R"((uniform type_ConstantBuffer_RenutUboFloat\n\{\n\s*vec4 v\[)256(\];\n\} )" + bloc + ";)");
    s = kTaille.Remplacer(s, [](const Prise& m) { return m.S(1) + "257" + m.S(2); });
  }
  return s;
}

std::string Sext(const std::string& t) {
  static const Motif kSigne(R"(int\(\(\((_\d+) >> (\d+)u\) & (\d+)u\) << (\d+)u\) >> (\d+))");
  return SurMain(t, [](const std::string& corps) {
    return kSigne.Remplacer(corps, [](const Prise& m) {
      const uint64_t masque = std::strtoull(m.S(3).c_str(), nullptr, 10);
      const int decal = Entier(m[2]), k1 = Entier(m[4]), k2 = Entier(m[5]);
      int n = 0;
      while (n < 64 && (masque >> n)) ++n;
      if (masque != (uint64_t(1) << n) - 1 || k1 != k2 || k1 != 32 - n || decal + n > 32 || n == 0) return m.S(0);
      return fmt::format("bitfieldExtract(int({}), {}, {})", m[1], decal, n);
    });
  });
}

namespace {

// convert_switch : le switch de `m` en if / else if, ou rien.
std::optional<std::string> SwitchEnSi(const std::string& b, const Prise& m) {
  static const Motif kCas(R"(\s*(case (\d+)u?:|default:))");
  static const Motif kBloc(R"(\s*\{)");
  const std::string retrait = m.S(1), var = m.S(2);
  const size_t ouvre = b.find('{', m.Fin() - 1);
  const size_t ferme = Fermante(b, ouvre, '{', '}');
  if (ferme == npos) return std::nullopt;
  const std::string dedans = b.substr(ouvre + 1, ferme - ouvre - 1);
  struct Cas {
    std::vector<std::string> valeurs;
    bool defaut;
    std::string corps;
  };
  std::vector<Cas> cas;
  std::vector<std::string> valeurs;
  bool defaut = false;
  size_t pos = 0;
  for (;;) {
    Prise c;
    const sv reste = sv(dedans).substr(pos);
    if (!kCas.Ici(reste, c)) break;
    if (c[1] == "default:") {
      defaut = true;
    } else {
      valeurs.push_back(c.S(2) + "u");
    }
    pos += c.Fin();
    Prise o;
    if (!kBloc.Ici(sv(dedans).substr(pos), o)) continue;  // plusieurs valeurs pour un bloc
    const size_t k = pos + o.Fin() - 1;
    const size_t e = Fermante(dedans, k, '{', '}');
    if (e == npos) return std::nullopt;
    const std::string bloc = dedans.substr(k + 1, e - k - 1);
    std::vector<std::pair<size_t, size_t>> st;
    if (!interne::Statements(bloc, st) || st.empty() ||
        Rogner(sv(bloc).substr(st.back().first, st.back().second - st.back().first)) != "break;")
      return std::nullopt;
    std::string tete = bloc.substr(0, st.back().first);
    if (interne::BreaksOutsideLoops(tete)) return std::nullopt;
    cas.push_back({std::move(valeurs), defaut, std::move(tete)});
    valeurs.clear();
    defaut = false;
    pos = e + 1;
  }
  if (!Rogner(sv(dedans).substr(pos)).empty() || !valeurs.empty() || cas.empty()) return std::nullopt;
  std::string sortie;
  const Cas* par_defaut = nullptr;
  size_t n = 0;
  for (const Cas& c : cas) {
    if (c.defaut) {
      if (par_defaut) return std::nullopt;
      par_defaut = &c;
      continue;
    }
    if (c.valeurs.empty()) return std::nullopt;
    std::string cond;
    for (const auto& v : c.valeurs) cond += (cond.empty() ? "" : " || ") + var + " == " + v;
    sortie += fmt::format("{0}{1} ({2})\n{0}{{{3}\n{0}}}\n", retrait, n++ ? "else if" : "if", cond, RognerFin(c.corps));
  }
  if (par_defaut) {
    if (n) sortie += retrait + "else\n";
    sortie += fmt::format("{0}{{{1}\n{0}}}\n", retrait, RognerFin(par_defaut->corps));
  }
  while (!sortie.empty() && sortie.back() == '\n') sortie.pop_back();
  return b.substr(0, m.Debut()) + "\n" + sortie + b.substr(ferme + 1);
}

}  // namespace

std::string SwitchIf(const std::string& t) {
  static const Motif kSwitch(R"(\n([ \t]*)switch \((_\d+)\)\n\1\{)");
  return SurMain(t, [](std::string b) {
    size_t pos = 0;
    Prise m;
    while (kSwitch.Chercher(b, m, pos)) {
      const size_t debut = m.Debut(), fin = m.Fin();
      auto neuf = SwitchEnSi(b, m);
      if (!neuf) {
        pos = fin;
        continue;
      }
      b = std::move(*neuf);
      pos = debut;
    }
    return b;
  });
}

std::string SelArm(const std::string& texte) {
  size_t a, b;
  if (!CorpsMain(texte, a, b)) return texte;
  const std::string corps = texte.substr(a, b - a);
  if (MotEntier(corps, "for") != npos || MotEntier(corps, "while") != npos) return texte;
  std::vector<std::string> lignes = interne::Lignes(corps);
  static const Motif kBooleens(R"(\b(?:bool|bvec[234]) (_\d+)\b)");
  static const Motif kEcrits(R"((?<![\w.])(_\d+)(?:\.[xyzw]+)?\s*(?:[-+*/%&|^]|<<|>>)?=(?!=))");
  static const Motif kDef(
      R"(^(\s*)((?:float|vec[234]|int|ivec[234]|uint|uvec[234]|bool|bvec[234])) (_\d+) = (.*);$)");
  static const Motif kAliasVecteur(R"(^\s*bvec[234] (_\d+) = bvec[234]\((_\d+)\);$)");
  static const Motif kAliasBool(R"(^\s*bool (_\d+) = (_\d+)(?: && \2)?;$)");
  static const Motif kVariable(R"(_\d+)");
  static const Motif kVariables(R"((?<![\w.])(_\d+))");
  static const Motif kAtome(
      R"((?:(_\d+)(?:\.[xyzw]{1,4})?|-?\d+\.\d+(?:e[-+]?\d+)?|-?\d+u?|true|false|)"
      R"((?:vec[234]|uvec[234]|ivec[234])\((?:-?\d+\.\d+(?:e[-+]?\d+)?|-?\d+u?)(?:, (?:-?\d+\.\d+(?:e[-+]?\d+)?|-?\d+u?))*\)))");
  std::unordered_set<std::string> booleens;
  for (const auto& m : kBooleens.Toutes(texte)) booleens.insert(m.S(1));
  struct Ecrits {
    int nombre = 0;
    size_t ligne = 0;  // la première
  };
  std::unordered_map<std::string, Ecrits> ecrits;
  std::vector<std::string> ordre;  // celui des premières écritures, comme le dict de Python
  std::vector<int> profondeur;
  std::unordered_map<std::string, size_t> haut;
  int d = 0;
  for (size_t i = 0; i < lignes.size(); ++i) {
    for (const auto& m : kEcrits.Toutes(lignes[i])) {
      Ecrits& e = ecrits[m.S(1)];
      if (e.nombre++ == 0) {
        e.ligne = i;
        ordre.push_back(m.S(1));
      }
    }
    const std::string s = Rogner(lignes[i]);
    if (s == "}") --d;
    profondeur.push_back(d);
    if (s == "{") ++d;
  }
  for (size_t i = 0; i < lignes.size(); ++i) {
    Prise m;
    if (profondeur[i] == 0 && kDef.Ici(lignes[i], m)) haut[m.S(3)] = i;
  }
  const auto une_fois = [&](const std::string& v) {
    const auto it = ecrits.find(v);
    return it != ecrits.end() && it->second.nombre == 1;
  };
  std::unordered_map<std::string, std::string> alias;
  for (const auto& v : ordre) {
    if (!une_fois(v)) continue;
    Prise m;
    const std::string& l = lignes[ecrits[v].ligne];
    if ((kAliasVecteur.Ici(l, m) || kAliasBool.Ici(l, m)) && m[1] == v) alias[v] = m.S(2);
  }
  const auto norme = [&](const std::string& c0) {
    std::string c = interne::Unparen(c0);
    for (auto it = alias.find(c); it != alias.end(); it = alias.find(c)) c = it->second;
    return c;
  };
  const auto atome = [&](const std::string& e0, size_t ligne) -> std::optional<std::string> {
    std::string e = interne::Unparen(e0);
    if (!kAtome.EstEntier(e)) return std::nullopt;
    for (const auto& m : kVariables.Toutes(e)) {
      const std::string n = m.S(1);
      const auto it = haut.find(n);
      if (!une_fois(n) || it == haut.end() || it->second >= ligne) return std::nullopt;
    }
    return e;
  };
  struct Def {
    std::string var, cond;
    std::optional<std::string> vrai, faux;
    size_t ligne;
  };
  size_t faits = 0;
  for (bool change = true; change;) {
    change = false;
    std::vector<Def> defs;
    for (size_t i = 0; i < lignes.size(); ++i) {
      Prise m;
      if (profondeur[i] != 0 || !kDef.Ici(lignes[i], m) || !une_fois(m.S(3))) continue;
      const std::string expr = interne::Unparen(m.S(4));
      const auto sels = interne::Selects(expr, booleens);
      if (sels.empty()) continue;
      const auto& s = sels[0];
      if (s.appel_a != 0 || s.appel_b != expr.size()) continue;
      const std::string c = norme(s.cond);
      if (!kVariable.EstEntier(c) || !une_fois(c)) continue;
      auto vrai = atome(expr.substr(s.vrai_a, s.vrai_b - s.vrai_a), i);
      auto faux = atome(expr.substr(s.faux_a, s.faux_b - s.faux_a), i);
      if (!vrai && !faux) continue;
      defs.push_back({m.S(3), c, std::move(vrai), std::move(faux), i});
    }
    if (defs.empty()) break;
    std::unordered_map<std::string, std::vector<const Def*>> par_cond;
    for (const auto& def : defs) par_cond[def.cond].push_back(&def);
    for (size_t i = 0; i < lignes.size(); ++i) {
      std::string l = lignes[i];
      for (int garde = 0; garde < 64; ++garde) {
        bool fait = false;
        auto sels = interne::Selects(l, booleens);
        std::stable_sort(sels.begin(), sels.end(), [](const auto& x, const auto& y) { return x.appel_a > y.appel_a; });
        for (const auto& s : sels) {
          const auto it = par_cond.find(norme(s.cond));
          if (it == par_cond.end()) continue;
          for (int bras = 0; bras < 2 && !fait; ++bras) {
            const size_t s0 = bras ? s.faux_a : s.vrai_a, s1 = bras ? s.faux_b : s.vrai_b;
            const std::string seg = l.substr(s0, s1 - s0);
            for (const Def* def : it->second) {
              if (def->ligne >= i) continue;
              const auto& par = bras ? def->faux : def->vrai;
              if (!par) continue;
              std::string neuf;
              size_t de = 0;
              for (size_t p = seg.find(def->var); p != npos; p = seg.find(def->var, p + 1)) {
                if (p < de || !VariableA(seg, p, def->var)) continue;
                neuf.append(seg, de, p - de);
                neuf += "(" + *par + ")";
                de = p + def->var.size();
              }
              neuf.append(seg, de);
              if (neuf != seg) {
                l = l.substr(0, s0) + neuf + l.substr(s1);
                ++faits;
                fait = true;
                break;
              }
            }
          }
          if (fait) break;
        }
        if (!fait) break;
      }
      if (l != lignes[i]) {
        lignes[i] = l;
        change = true;
      }
    }
  }
  if (!faits) return texte;
  return texte.substr(0, a) + interne::Joindre(lignes) + texte.substr(b);
}

std::string PlainFetch(const std::string& t) {
  if (DeclareConstante(t, 926) || !Contient(t, ">> 16u")) return t;
  static const Motif kBloc(
      R"(bool (_\d+);\s*if \((?:!\(\((_\d+) \| (_\d+)\) != 0u\)|\(\((_\d+) & 15u\) \| \((_\d+) & 7u\)\) == 0u)"
      R"(|\((_\d+) \| (_\d+)\) == 0u|(_\d+))\)\s*\{\s*\1 = (_\d+) != 0;\s*\}\s*else\s*\{\s*\1 = true;\s*\})");
  static const Motif kPaire(
      R"(bool (_\d+) = (?:!\(\((_\d+) \| (_\d+)\) != 0u\)|\(\((_\d+) & 15u\) \| \((_\d+) & 7u\)\) == 0u)"
      R"(|\((_\d+) \| (_\d+)\) == 0u);)");
  static const Motif kAlias15(R"(uint (_\d+) = (_\d+) & 15u;)");
  static const Motif kAlias7(R"(uint (_\d+) = (_\d+) & 7u;)");
  static const Motif kSignes(R"(uint (_\d+) = \(g_UboShared\.v\[(\d+)u\]\.([xyzw]) >> 16u\) & 15u;)");
  static const Motif kSignesBruts(R"(uint (_\d+) = g_UboShared\.v\[(\d+)u\]\.([xyzw]) >> 16u;)");
  static const Motif kGamma(R"(uint (_\d+) = \(g_UboShared\.v\[(\d+)u\]\.([xyzw]) >> 13u\) & 7u;)");
  static const Motif kGammaBrut(R"(uint (_\d+) = g_UboShared\.v\[(\d+)u\]\.([xyzw]) >> 13u;)");
  static const Motif kExposant(R"(int (_\d+) = int\(g_UboShared\.v\[(\d+)u\]\.([xyzw]) << 6u\) >> 26;)");
  using Octets = std::unordered_map<std::string, int>;
  const auto relever = [&](std::initializer_list<const Motif*> motifs) {
    Octets o;
    for (const Motif* x : motifs)
      for (const auto& m : x->Toutes(t)) o[m.S(1)] = Entier(m[2]) * 16 + Composante(m[3]) * 4;
    return o;
  };
  const auto premier = [](const Prise& m, int x, int y, int z) { return m.A(x) ? m.S(x) : m.A(y) ? m.S(y) : m.S(z); };
  std::unordered_map<std::string, std::pair<std::string, std::string>> paires;
  for (const auto& m : kPaire.Toutes(t)) paires[m.S(1)] = {premier(m, 2, 4, 6), premier(m, 3, 5, 7)};
  std::unordered_map<std::string, std::string> alias15, alias7;
  for (const auto& m : kAlias15.Toutes(t)) alias15[m.S(1)] = m.S(2);
  for (const auto& m : kAlias7.Toutes(t)) alias7[m.S(1)] = m.S(2);
  const Octets signes = relever({&kSignes, &kSignesBruts}), gammas = relever({&kGamma, &kGammaBrut});
  const Octets exposants = relever({&kExposant});
  const auto octet = [](const Octets& o, const std::string& v, const std::unordered_map<std::string, std::string>* alias) {
    auto it = o.find(v);
    if (it == o.end() && alias) {
      const auto al = alias->find(v);
      if (al != alias->end()) it = o.find(al->second);
    }
    return it == o.end() ? -1 : it->second;
  };
  const bool vertex = AGlPosition(t);
  std::string s;
  size_t i = 0;
  bool viva = false;
  for (const auto& m : kBloc.Toutes(t)) {
    std::string x = premier(m, 2, 4, 6), y = premier(m, 3, 5, 7);
    if (m.A(8)) {
      const auto it = paires.find(m.S(8));
      if (it == paires.end()) continue;
      std::tie(x, y) = it->second;
    }
    const int sb = octet(signes, x, &alias15), gb = octet(gammas, y, &alias7), eb = octet(exposants, m.S(9), nullptr);
    if (sb < 0 || gb < 0 || eb < 0) continue;
    if (sb != gb || sb < 384 || sb >= 512 || eb >= 384 || eb % 128 != sb - 384) continue;
    std::string porte = fmt::format("((g_sasrtPlainFetch >> {}u) & 1u) == 0u", (sb - 384) / 4);
    if (vertex) {
      porte = "(!g_vivaRound || " + porte + ")";
      viva = true;
    }
    s.append(t, i, m.Fin() - i);
    s += fmt::format("\n    {0} = {0} && {1};", m[1], porte);
    i = m.Fin();
  }
  if (i == 0) return t;
  s.append(t, i);
  s = InsertGlobals(s, DeclPlainFetch());
  return viva ? AvecVivaRound(s) : s;
}

std::string FetchConv(const std::string& texte) {
  if (Contient(texte, "g_sasrtConvKnown") || !Contient(texte, ">> 16u")) return texte;
  static const Motif kExposant(R"(^(\s*int (_\d+) = )(int\(g_UboShared\.v\[([0-3])u\]\.([xyzw]) << 6u\) >> 26);$)", kLignes);
  static const Motif kExposant3(
      R"(^(\s*int (_\d+) = )(int\(g_UboShared\.v\[(8|9|10|11|16|17|18|19)u\]\.([xyzw]) << 6u\) >> 26);$)", kLignes);
  static const Motif kGamma(R"(^(\s*uint (_\d+) = )(\(g_UboShared\.v\[(2[4-7])u\]\.([xyzw]) >> 13u\) & 7u);$)", kLignes);
  static const Motif kGammaBrut(R"(^(\s*uint (_\d+) = )(g_UboShared\.v\[(2[4-7])u\]\.([xyzw]) >> 13u);$)", kLignes);
  static const Motif kEntier(R"(^(\s*uint (_\d+) = )(\(g_UboShared\.v\[(2[4-7])u\]\.([xyzw]) >> 5u\) & 255u);$)", kLignes);
  static const Motif kEntierBrut(R"(^(\s*uint (_\d+) = )(g_UboShared\.v\[(2[4-7])u\]\.([xyzw]) >> 5u);$)", kLignes);
  static const Motif kSignes(R"(^(\s*uint (_\d+) = )(\(g_UboShared\.v\[(2[4-7])u\]\.([xyzw]) >> 16u\) & 15u);$)", kLignes);
  static const Motif kSignesBruts(R"(^(\s*uint (_\d+) = )(g_UboShared\.v\[(2[4-7])u\]\.([xyzw]) >> 16u);$)", kLignes);
  static const Motif kPermisGamma(R"((?: & (?:7|1|2|4)u\b| >> [12]u\) & 1u))");
  static const Motif kPermisSignes(R"((?: & (?:15|1|2|4|8)u\b| >> [123]u\) & 1u))");
  std::string t = texte;
  std::set<int> places, exposants;
  const auto place = [](const Prise& m, int base) { return (Entier(m[4]) - base) * 4 + Composante(m[5]); };
  // _fc_raw_uses_ok
  const auto permis = [&](size_t fin, const std::string& var, const Motif& motif) {
    Prise p;
    for (size_t u = MotEntier(t, var, fin); u != npos; u = MotEntier(t, var, u + var.size()))
      if (!motif.Ici(t, p, u + var.size())) return false;
    return true;
  };
  const auto remplacer = [&](const Motif& motif, const Motif* brut, int base, const char* valeur) {
    t = motif.Remplacer(t, [&](const Prise& m) {
      const int r = place(m, base);
      if (r >= 16 || (brut && !permis(m.Fin(), m.S(2), *brut))) return m.S(0);
      places.insert(r);
      return fmt::format("{}g_sasrtConvKnown{} ? {} : ({});", m[1], r, fmt::format(fmt::runtime(valeur), r), m[3]);
    });
  };
  remplacer(kSignes, nullptr, 24, "(g_sasrtConv{} & 15u)");
  remplacer(kSignesBruts, &kPermisSignes, 24, "(g_sasrtConv{} & 15u)");
  remplacer(kGamma, nullptr, 24, "((g_sasrtConv{} >> 4u) & 7u)");
  remplacer(kGammaBrut, &kPermisGamma, 24, "((g_sasrtConv{} >> 4u) & 7u)");
  remplacer(kExposant, nullptr, 0, "(int(g_sasrtConv{} << 19u) >> 26)");
  t = kExposant3.Remplacer(t, [&](const Prise& m) {
    const int v = Entier(m[4]);
    const bool cube = v >= 16;
    const int r = (v - (cube ? 16 : 8)) * 4 + Composante(m[5]);
    if (r >= 16) return m.S(0);
    const int c = (r < 8 ? (cube ? 966 : 958) : (cube ? 1332 : 1316)) + r;
    exposants.insert(c);
    return fmt::format("{0}((g_sasrtExp{1} >> 7u) != 0u) ? (int(g_sasrtExp{1} << 26u) >> 26) : ({2});", m[1], c, m[3]);
  });
  const auto champ_entier = [&](const Prise& m) {
    const int r = place(m, 24);
    if (r >= 16) return m.S(0);
    places.insert(r);
    return fmt::format("{0}g_sasrtConvKnown{1} ? ((((g_sasrtConv{1} >> 13u) & 1u) != 0u) ? ({2}) : 0u) : ({2});", m[1], r, m[3]);
  };
  t = kEntier.Remplacer(t, champ_entier);
  struct Usage {
    int tous = 0, masques = 0;
  };
  std::unordered_map<std::string, Usage> decalages;
  for (const auto& m : kEntierBrut.Toutes(t)) decalages[m.S(2)];
  if (!decalages.empty()) {
    static const Motif kUsage(R"(\b(_\d+)\b( & (\d+)u\b)?)");
    static const Motif kOperateur(R"((?:[-+*/%<>] |[-~!])$)");
    for (const auto& m : kUsage.Toutes(t)) {
      const auto it = decalages.find(m.S(1));
      if (it == decalages.end()) continue;
      ++it->second.tous;
      const size_t d = m.Debut();
      const bool seul = !kOperateur.Dans(sv(t).substr(d < 2 ? 0 : d - 2, d < 2 ? d : 2));
      if (seul && m.A(3) && std::strtoull(m.S(3).c_str(), nullptr, 10) < 256) ++it->second.masques;
    }
    t = kEntierBrut.Remplacer(t, [&](const Prise& m) {
      const Usage& u = decalages[m.S(2)];
      return u.tous == u.masques + 1 ? champ_entier(m) : m.S(0);
    });
  }
  if (places.empty() && exposants.empty()) return texte;
  std::string decl;
  for (const int r : places) {
    const int c = r < 8 ? 950 + r : 1300 + r;
    decl += Constante(c) + fmt::format("const uint g_sasrtConv{0} = SPIRV_CROSS_CONSTANT_ID_{1};\n"
                                       "const bool g_sasrtConvKnown{0} = (g_sasrtConv{0} >> 15u) != 0u;\n", r, c);
  }
  for (const int c : exposants) decl += Constante(c) + fmt::format("const uint g_sasrtExp{0} = SPIRV_CROSS_CONSTANT_ID_{0};\n", c);
  return InsertGlobals(t, decl);
}

std::string OneX(const std::string& texte) {
  if (DeclareConstante(texte, 926) && Contient(texte, "g_sasrtOneX")) return texte;
  static const Motif kCode(R"(^(\s*uint (_\d+) = )(\(g_UboShared\.v\[\d+u\]\.[xyzw] >> 26u\) & 7u);$)", kLignes);
  static constexpr sv kEchelle = "uintBitsToFloat(g_UboShared.v[83u].z)";
  size_t a, b;
  const bool echelle = CorpsMain(texte, a, b) && Contient(texte.substr(a, b - a), kEchelle);
  if (!kCode.Dans(texte) && !echelle) return texte;
  std::string t = kCode.Remplacer(texte, [](const Prise& m) { return fmt::format("{}g_sasrtOneX ? 0u : ({});", m[1], m[3]); });
  if (echelle) t = SurMain(t, [](const std::string& c) { return Remplacer(c, kEchelle, fmt::format("(g_sasrtOneX ? 1.0 : {})", kEchelle)); });
  const bool vertex = AGlPosition(t);
  const std::string onex = vertex ? "const bool g_sasrtOneX = ((g_sasrtPlainFetch >> 31u) != 0u) && g_vivaRound;\n"
                                  : "const bool g_sasrtOneX = (g_sasrtPlainFetch >> 31u) != 0u;\n";
  static const std::string kAncre = "const uint g_sasrtPlainFetch = SPIRV_CROSS_CONSTANT_ID_926;\n";
  t = Contient(t, kAncre) ? Remplacer(t, kAncre, kAncre + onex, 1) : InsertGlobals(t, DeclPlainFetch() + onex);
  return vertex ? AvecVivaRound(t) : t;
}

std::string ClipSpec(const std::string& t) {
  static const Motif kEcrit(R"(^(\s*)(gl_ClipDistance\[0u?\]\s*=[^;]*;)$)", kLignes);
  if (CompterMots(t, "gl_ClipDistance") != 2 || kEcrit.Compter(t) != 1) return t;
  return AvantMain(kEcrit.Remplacer(t, [](const Prise& m) { return fmt::format("{}if (g_sasrtUserClip != 0u) {{ {} }}", m[1], m[2]); }),
                   Constante(929, "1u") + "const uint g_sasrtUserClip = SPIRV_CROSS_CONSTANT_ID_929;\n");
}

std::string VsEpi(const std::string& texte) {
  static constexpr sv kEcran = "if (g_UboShared.v[60u].z != 0u)";
  static const Motif kRemise(R"(float (_\d+) = uintBitsToFloat\(g_UboShared\.v\[94u\]\.x\);)");
  if (DeclareConstante(texte, 932) || Compter(texte, kEcran) != 1) return texte;
  std::string t = Remplacer(texte, kEcran, "if (((g_sasrtVsEpi & 1u) != 0u) ? ((g_sasrtVsEpi & 2u) != 0u) : (g_UboShared.v[60u].z != 0u))");
  Prise m;
  if (kRemise.Chercher(t, m)) {
    const std::string v = m.S(1), test = "if (" + v + " != 0.0)";
    if (Compter(t, test) == 1)
      t = Remplacer(t, test, "if (((g_sasrtVsEpi & 4u) != 0u) ? ((g_sasrtVsEpi & 8u) != 0u) : (" + v + " != 0.0))");
  }
  return InsertGlobals(t, Constante(932) + "const uint g_sasrtVsEpi = SPIRV_CROSS_CONSTANT_ID_932;\n");
}

std::string FetchEndian(const std::string& t) {
  if (DeclareConstante(t, 937) || !Contient(t, "g_DkAddressWindow")) return t;
  static const Motif kOrdre(R"(\b(uint _\d+ = )(g_UboShared\.v\[(\d+)u\]\.([xyzw]) & 3u);)");
  const std::string s = kOrdre.Remplacer(t, [](const Prise& m) {
    const int octet = Entier(m[3]) * 16 + Composante(m[4]) * 4;
    if (octet < 832 || octet >= 960) return m.S(0);
    const int i = (octet - 832) / 4;
    return fmt::format("{}(((g_sasrtEndianSet >> {}u) & 1u) != 0u) ? (({} >> {}u) & 3u) : ({});", m[1], i,
                       i < 16 ? "g_sasrtEndianLo" : "g_sasrtEndianHi", 2 * (i % 16), m[2]);
  });
  if (s == t) return t;
  return InsertGlobals(s, Constante(937) + "const uint g_sasrtEndianSet = SPIRV_CROSS_CONSTANT_ID_937;\n" + Constante(938) +
                              "const uint g_sasrtEndianLo = SPIRV_CROSS_CONSTANT_ID_938;\n" + Constante(939) +
                              "const uint g_sasrtEndianHi = SPIRV_CROSS_CONSTANT_ID_939;\n");
}

std::string VFetch(const std::string& t) {
  static const std::string kBase = "uint(gl_VertexID) + g_UboShared.v[65u].w";
  if (Contient(t, "g_ssasrBF") || Contient(t, "g_ssasrVsFlags") || (!Contient(t, "576u + (g_UboShared.v[") && !Contient(t, kBase)))
    return t;
  size_t a, b;
  if (!CorpsMain(t, a, b)) return t;
  static const Motif kPlace(R"(uint (_\d+) = 576u \+ \(g_UboShared\.v\[(\d+)u\]\.x \* 4u\);)");
  static const Motif kDeclaration(R"(uint (_\d+) = )");
  std::string corps = t.substr(a, b - a);
  std::set<int> lus, types;
  bool selk = false;
  std::vector<std::pair<std::string, int>> sites;
  for (const auto& m : kPlace.Toutes(corps)) sites.emplace_back(m.S(1), Entier(m[2]) - 66);
  for (const auto& [var, k] : sites) {
    if (k < 0 || k >= 16) continue;
    lus.insert(k);
    Prise haut, bas;
    const Motif mh("uint (_\\d+) = " + var + " >> 4u;"), mb("uint (_\\d+) = \\(" + var + " >> 2u\\) & 3u;");
    if (!mh.Chercher(corps, haut) || !mb.Chercher(corps, bas)) continue;
    const std::string lu = fmt::format("dk_pick_uvec4(g_UboShared.v[{}], uint({})) & 3u", haut[1], bas[1]);
    const std::string connu = fmt::format("(((g_ssasrBF{0} & 128u) != 0u) ? ((g_ssasrBF{0} >> 24u) & 3u) : ({1}))", k, lu);
    corps = Remplacer(corps, lu, connu);
    std::string ordre;
    for (size_t p = corps.find(connu + ";"); p != npos && ordre.empty(); p = corps.find(connu + ";", p + 1)) {
      Prise d;
      const size_t ligne = corps.rfind('\n', p) + 1;
      for (size_t q = ligne; q < p && kDeclaration.Chercher(corps, d, q) && d.Debut() < p; q = d.Debut() + 1)
        if (d.Fin() == p) {
          ordre = d.S(1);
          break;
        }
    }
    if (ordre.empty()) continue;
    const Motif mv("bool (_\\d+) = " + ordre + " == [123]u;");
    std::vector<std::string> bools;
    for (const auto& m : mv.Toutes(corps)) bools.push_back(m.S(1));
    for (const auto& bv : bools) {
      corps = Remplacer(corps, "dk_sel(" + bv + ", ", fmt::format("dk_selk(((g_ssasrBF{} & 134217728u) != 0u), {}, ", k, bv));
      selk = true;
    }
  }
  for (const int k : lus) {
    corps = Remplacer(corps, fmt::format("g_UboShared.v[{}u].x", 66 + k), fmt::format("DK_BF_IDX{}", k));
    corps = Remplacer(corps, fmt::format("g_UboShared.v[{}u].y", 66 + k), fmt::format("DK_BF_OFF{}", k));
    corps = Remplacer(corps, fmt::format("g_UboShared.v[{}u].z", 66 + k), fmt::format("DK_BF_STRIDE{}", k));
  }
  for (int k = 4; k < 16; ++k) {
    const std::string mot = fmt::format("g_UboShared.v[{}u].w", 66 + k);
    if (!Contient(corps, mot)) continue;
    corps = Remplacer(corps, mot, fmt::format("DK_FETCH_TYPE{}", k));
    types.insert(k);
  }
  const bool base = Contient(corps, kBase);
  if (base) corps = Remplacer(corps, kBase, "uint(gl_VertexID) + (((g_ssasrVsFlags & 1u) != 0u) ? 0u : g_UboShared.v[65u].w)");
  if (lus.empty() && types.empty() && !base) return t;
  std::string decl;
  if (base) decl += Constante(1377) + "const uint g_ssasrVsFlags = SPIRV_CROSS_CONSTANT_ID_1377;\n";
  if (selk) decl += "uint dk_selk(bool fold, bool c, uint a, uint b) { return fold ? (c ? a : b) : mix(b, a, c); }\n";
  for (const int k : lus)
    decl += Constante(1361 + k) +
            fmt::format("const uint g_ssasrBF{0} = SPIRV_CROSS_CONSTANT_ID_{1};\n"
                        "#define DK_BF_IDX{0} (((g_ssasrBF{0} & 32u) != 0u) ? (64u + (g_ssasrBF{0} & 31u)) : g_UboShared.v[{2}u].x)\n"
                        "#define DK_BF_OFF{0} (((g_ssasrBF{0} & 64u) != 0u) ? ((g_ssasrBF{0} >> 8u) & 255u) : g_UboShared.v[{2}u].y)\n"
                        "#define DK_BF_STRIDE{0} (((g_ssasrBF{0} & 64u) != 0u) ? ((g_ssasrBF{0} >> 16u) & 255u) : g_UboShared.v[{2}u].z)\n",
                        k, 1361 + k, 66 + k);
  for (const int k : types) {
    const int c = k < 9 ? 980 + k - 4 : 1380 + k;
    decl += Constante(c) + fmt::format("const uint g_ssasrFetchType{0} = SPIRV_CROSS_CONSTANT_ID_{1};\n"
                                       "#define DK_FETCH_TYPE{0} ((g_ssasrFetchType{0} != 0u) ? (g_ssasrFetchType{0} - 1u) : g_UboShared.v[{2}u].w)\n",
                                       k, c, 66 + k);
  }
  return AvantMain(t.substr(0, a) + corps + t.substr(b), decl);
}

namespace {
bool FacteurExport(sv x) {  // _expfmt_factor
  int niveau = 0;
  for (size_t k = 0; k < x.size(); ++k) {
    const char c = x[k];
    niveau += (c == '(' || c == '[') - (c == ')' || c == ']');
    if (niveau < 0 || (niveau == 0 && k > 0 && sv("+-?:<>=&|^%/,").find(c) != sv::npos)) return false;
  }
  return niveau == 0;
}
}  // namespace

std::string ExpFmt(const std::string& t) {
  if (DeclareConstante(t, 940) || !Contient(t, "vec4(0.0, 1.0, 0.0, 0.0)")) return t;
  static const Motif kIndice(R"(vec4 (_\d+) = ([^;\n]+) \* vec4\(0\.0, 1\.0, 0\.0, 0\.0\);)");
  static const Motif kExport(R"(vec4 (_\d+) = \(([^;\n]+) \* vec4\(0\.0, 1\.0, 0\.0, 0\.0\)\) \+ g_UboVertex\.v\[(\d+)u\]\.xyzw;)");
  static const Motif kSomme(R"(vec4 (_\d+) = (_\d+) \+ g_UboVertex\.v\[(\d+)u\]\.xyzw;)");
  static const Motif kMot(R"(floatBitsToUint\((_\d+)\.z\))");
  std::map<std::string, int> registres;
  std::set<std::string> indices;
  for (const auto& m : kExport.Toutes(t))
    if (FacteurExport(m[2])) registres[m.S(1)] = Entier(m[3]);
  for (const auto& m : kIndice.Toutes(t))
    if (FacteurExport(m[2])) indices.insert(m.S(1));
  for (const auto& m : kSomme.Toutes(t))
    if (indices.count(m.S(2))) registres[m.S(1)] = Entier(m[3]);
  bool bancs = false;
  for (auto it = registres.begin(); it != registres.end();) {
    if (it->second % 32 < 31 && it->second < 256) {
      bancs = bancs || it->second > 31;
      ++it;
    } else {
      it = registres.erase(it);
    }
  }
  if (registres.empty()) return t;
  const std::string s = kMot.Remplacer(t, [&](const Prise& m) {
    const auto it = registres.find(m.S(1));
    if (it == registres.end()) return m.S(0);
    const int banc = it->second / 32, n = it->second % 32;
    const std::string rang = fmt::format("bitCount(g_sasrtExpSet & {}u)", (1u << n) - 1u);
    return fmt::format("((((g_sasrtExpSet >> {0}u) & 1u) != 0u{1}) ? (({2} == 0) ? g_sasrtExpZ0 : (({2} == 1) ? g_sasrtExpZ1 : "
                       "g_sasrtExpZ2)) : {3})",
                       n, bancs ? fmt::format(" && (g_renutExpBank == {}u)", banc) : "", rang, m[0]);
  });
  if (s == t) return t;
  std::string decl;
  static constexpr const char* kNoms[] = {"g_sasrtExpSet", "g_sasrtExpZ0", "g_sasrtExpZ1", "g_sasrtExpZ2"};
  for (int k = 0; k < 4; ++k) decl += Constante(940 + k) + fmt::format("const uint {} = SPIRV_CROSS_CONSTANT_ID_{};\n", kNoms[k], 940 + k);
  if (bancs) decl += Constante(946) + "const uint g_renutExpBank = SPIRV_CROSS_CONSTANT_ID_946;\n";
  return InsertGlobals(s, decl);
}

std::string VsKill(const std::string& t, bool vertex) {
  static const Motif kNan(
      R"(^(\s*)gl_Position = (mix\((\w+), vec4\(uintBitsToFloat\(0x7fc00000u /\* nan \*/\)\), bvec4\((\w+)\)\));$)", kLignes);
  static const std::string kDecl = Constante(914) + "const uint g_banjoVsKillAnd = SPIRV_CROSS_CONSTANT_ID_914;\n";
  size_t a, b;
  if (!CorpsMain(t, a, b)) return t;
  if (vertex) {
    if (!Contient(t, "gl_Position") || !kNan.Dans(t)) return t;
    return AvantMain(kNan.Remplacer(t, [](const Prise& m) {
      return fmt::format("{0}if (g_banjoVsKillAnd != 0u)\n{0}{{\n{0}    gl_Position = {1};\n{0}    dk_kill_v = {2} ? 1.0 : 0.0;\n"
                         "{0}}}\n{0}else\n{0}{{\n{0}    gl_Position = {3};\n{0}}}", m[1], m[3], m[4], m[2]);
    }), kDecl + " layout(location = 30) out float dk_kill_v;\n");
  }
  static constexpr sv kMain = "\nvoid main()\n{\n";
  const size_t m = t.find(kMain);
  if (m == npos) return t;
  const size_t fin = m + kMain.size();
  return AvantMain(t.substr(0, fin) + "    if (g_banjoVsKillAnd != 0u)\n    {\n        if (dk_kill_v >= 0.9999)\n        {\n"
                   "            discard;\n        }\n    }\n" + t.substr(fin), kDecl + " layout(location = 30) in float dk_kill_v;\n");
}

namespace {

size_t FinParenthese(const std::string& t, size_t i) {  // _paren_end : l'indice après la fermante, ou npos
  const size_t f = Fermante(t, i, '(', ')');
  return f == npos ? npos : f + 1;
}
std::vector<std::string> Arguments(sv t) {  // _top_args
  std::vector<std::string> s;
  int niveau = 0;
  size_t debut = 0;
  for (size_t k = 0; k < t.size(); ++k) {
    if (t[k] == '(') ++niveau;
    else if (t[k] == ')') --niveau;
    else if (t[k] == ',' && niveau == 0) {
      s.push_back(Rogner(t.substr(debut, k - debut)));
      debut = k + 1;
    }
  }
  s.push_back(Rogner(t.substr(debut)));
  return s;
}
bool Sature(const std::string& e) {  // _saturated
  if (e.compare(0, 6, "clamp(") != 0 || FinParenthese(e, 5) != e.size()) return false;
  const auto a = Arguments(sv(e).substr(6, e.size() - 7));
  return a.size() == 3 && a[1] == "0.0" && a[2] == "1.0";
}

// _sun_sel, avec la vérification (constante 1407), et _sun_verify_finish.
std::string ChoixSoleil(sv cond, sv neuf, sv ancien, bool verifie = true) {
  if (!verifie) return fmt::format("(({}) ? ({}) : ({}))", cond, neuf, ancien);
  return fmt::format("(({0}) ? (g_ssasrSunVerify ? dk_sun_check({1}, {2}) : ({1})) : ({2}))", cond, neuf, ancien);
}
std::string FinSoleil(const std::string& t) {
  size_t a, b;
  if (Contient(t, "g_dkSunBad") || !Contient(t, "g_ssasrSunVerify") || !Contient(t, "out_var_SV_Target0") || !CorpsMain(t, a, b))
    return t;
  const std::string s = t.substr(0, a) + RognerFin(t.substr(a, b - a)) +
                        "\n    if (g_ssasrSunVerify && g_dkSunBad)\n    {\n        out_var_SV_Target0 = vec4(1.0, 0.0, 1.0, 1.0);\n    }\n" +
                        t.substr(b);
  return InsertGlobals(AvantMain(s, kFonctionsSoleil), Constante(1407) + "const bool g_ssasrSunVerify = SPIRV_CROSS_CONSTANT_ID_1407 != 0u;\n");
}

}  // namespace

std::string LogClamp(const std::string& t) {
  size_t a, b;
  if (!CorpsMain(t, a, b) || !Contient(t, "clamp(log2(")) return t;
  static const Motif kMax(R"(\bfloat (_\d+) = uintBitsToFloat\(g_UboShared\.v\[83u\]\.w\);)");
  static const Motif kVariable(R"(_\d+)");
  static const Motif kClamp(R"(\bclamp\((?=log2\())");
  const std::string corps = t.substr(a, b - a);
  Prise m;
  if (!kMax.Chercher(corps, m)) return t;
  const auto une_fois = [&](const std::string& v) {
    return Motif("(?<![\\w.])" + v + "(?:\\.[xyzw]+)?\\s*(?:(?:[-+*/%&|^]|<<|>>)?=(?!=)|\\+\\+|--)").Compter(corps) == 1;
  };
  const std::string haut = m.S(1);
  std::set<std::string> bas = {"-" + haut};
  Prise lo;
  if (Motif("\\bfloat (_\\d+) = -" + haut + ";").Chercher(corps, lo) && une_fois(lo.S(1))) bas.insert(lo.S(1));
  if (!une_fois(haut)) return t;
  std::unordered_map<std::string, bool> connus;
  const auto zero_a_un = [&](const std::string& e) {
    if (!kVariable.EstEntier(e)) return Sature(e);
    const auto it = connus.find(e);
    if (it != connus.end()) return it->second;
    Prise d;
    return connus[e] = Motif("\\bfloat " + e + " = ([^;]*);").Chercher(corps, d) && Sature(Rogner(d[1])) && une_fois(e);
  };
  std::string s;
  size_t i = 0;
  bool fait = false;
  for (const auto& c : kClamp.Toutes(corps)) {
    if (c.Debut() < i) continue;
    const size_t fin = FinParenthese(corps, c.Fin() - 1);
    if (fin == npos) continue;
    const auto args = Arguments(sv(corps).substr(c.Fin(), fin - 1 - c.Fin()));
    if (args.size() != 3 || args[2] != haut || !bas.count(args[1]) || FinParenthese(args[0], 4) != args[0].size() ||
        !zero_a_un(Rogner(sv(args[0]).substr(5, args[0].size() - 6))))
      continue;
    s.append(corps, i, c.Debut() - i);
    s += "max(" + args[0] + ", " + args[1] + ")";
    i = fin;
    fait = true;
  }
  if (!fait) return t;
  return t.substr(0, a) + s + corps.substr(i) + t.substr(b);
}

// ---- preshader : les calculs du pixel shader qui ne dépendent que des constantes du dessin, faits par le processeur.
namespace {

struct Noeud {  // _PreNode
  enum Genre { kNum, kId, kMem, kIdx, kUn, kBin, kTern, kCall, kParen } k;
  std::string v;
  std::vector<std::unique_ptr<Noeud>> a;
  size_t s, e;
};
using PNoeud = std::unique_ptr<Noeud>;

struct Jeton {
  enum Genre { kNum, kId, kOp, kFin } genre = kFin;
  std::string v;
  size_t s = 0, e = 0;
};

int Priorite(const Jeton& j) {  // _PRE_BIN
  static const std::unordered_map<std::string, int> kPriorites = {
      {"||", 1}, {"^^", 2}, {"&&", 3}, {"|", 4}, {"^", 5}, {"&", 6}, {"==", 7}, {"!=", 7}, {"<", 8}, {">", 8},
      {"<=", 8}, {">=", 8}, {"<<", 9}, {">>", 9}, {"+", 10}, {"-", 10}, {"*", 11}, {"/", 11}, {"%", 11}};
  if (j.genre != Jeton::kOp) return 0;
  const auto it = kPriorites.find(j.v);
  return it == kPriorites.end() ? 0 : it->second;
}

// _PreParser ; une expression non comprise met `echec`.
struct Analyseur {
  std::vector<Jeton> t;
  size_t i = 0;
  bool echec = false;

  static PNoeud Neuf(Noeud::Genre k, std::string v, size_t s, size_t e) {
    auto n = std::make_unique<Noeud>();
    n->k = k;
    n->v = std::move(v);
    n->s = s;
    n->e = e;
    return n;
  }
  const Jeton& Vu() const {
    static const Jeton kRien;
    return i < t.size() ? t[i] : kRien;
  }
  bool Est(const char* op) const { return Vu().genre != Jeton::kFin && Vu().v == op; }
  Jeton Prendre(const char* op = nullptr) {
    if (Vu().genre == Jeton::kFin || (op && Vu().v != op)) {
      echec = true;
      return {};
    }
    return t[i++];
  }
  PNoeud Vide() { return Neuf(Noeud::kId, "", 0, 0); }

  PNoeud Expr() {
    PNoeud c = Binaire(1);
    if (echec || !Est("?")) return c;
    Prendre();
    PNoeud x = Expr();
    if (echec) return c;
    Prendre(":");
    if (echec) return c;
    PNoeud y = Expr();
    PNoeud n = Neuf(Noeud::kTern, "", c->s, y->e);
    n->a.push_back(std::move(c));
    n->a.push_back(std::move(x));
    n->a.push_back(std::move(y));
    return n;
  }
  PNoeud Binaire(int prec) {
    PNoeud g = Unaire();
    while (!echec) {
      const int p = Priorite(Vu());
      if (p == 0 || p < prec) return g;
      const Jeton op = Prendre();
      PNoeud d = Binaire(p + 1);
      PNoeud n = Neuf(Noeud::kBin, op.v, g->s, d->e);
      n->a.push_back(std::move(g));
      n->a.push_back(std::move(d));
      g = std::move(n);
    }
    return g;
  }
  PNoeud Unaire() {
    const Jeton j = Vu();
    if (j.genre == Jeton::kOp && (j.v == "-" || j.v == "!" || j.v == "~" || j.v == "+")) {
      Prendre();
      PNoeud x = Unaire();
      PNoeud n = Neuf(Noeud::kUn, j.v, j.s, x->e);
      n->a.push_back(std::move(x));
      return n;
    }
    return Suffixe(Primaire());
  }
  PNoeud Primaire() {
    const Jeton j = Prendre();
    if (echec) return Vide();
    if (j.genre == Jeton::kNum) return Neuf(Noeud::kNum, j.v, j.s, j.e);
    if (j.genre == Jeton::kId) {
      if (!Est("(")) return Neuf(Noeud::kId, j.v, j.s, j.e);
      Prendre();
      PNoeud n = Neuf(Noeud::kCall, j.v, j.s, 0);
      if (!Est(")")) {
        n->a.push_back(Expr());
        while (!echec && Est(",")) {
          Prendre();
          n->a.push_back(Expr());
        }
      }
      if (echec) return n;
      n->e = Prendre(")").e;
      return n;
    }
    if (j.v == "(") {
      PNoeud x = Expr();
      if (echec) return x;
      PNoeud n = Neuf(Noeud::kParen, "", j.s, 0);
      n->e = Prendre(")").e;
      n->a.push_back(std::move(x));
      return n;
    }
    echec = true;
    return Vide();
  }
  PNoeud Suffixe(PNoeud x) {
    while (!echec) {
      if (Est(".")) {
        Prendre();
        const Jeton nom = Prendre();
        PNoeud n = Neuf(Noeud::kMem, nom.v, x->s, nom.e);
        n->a.push_back(std::move(x));
        x = std::move(n);
      } else if (Est("[")) {
        Prendre();
        PNoeud idx = Expr();
        if (echec) return x;
        PNoeud n = Neuf(Noeud::kIdx, "", x->s, Prendre("]").e);
        n->a.push_back(std::move(x));
        n->a.push_back(std::move(idx));
        x = std::move(n);
      } else {
        return x;
      }
    }
    return x;
  }
};

// _pre_tokens et _pre_parse
PNoeud Analyser(sv texte) {
  static const Motif kJeton(
      R"(\s*(?:(\d+\.\d*(?:[eE][+-]?\d+)?|\d+[eE][+-]?\d+|\d+u?)|([A-Za-z_]\w*)|)"
      R"((&&|\|\||\^\^|==|!=|<=|>=|<<|>>|[-+*/%<>!~&|^?:()\[\],.])))");
  Analyseur p;
  for (size_t i = 0; i < texte.size();) {
    Prise m;
    if (!kJeton.Ici(texte, m, i) || m.Fin() == i) {
      if (Rogner(texte.substr(i)).empty()) break;
      return nullptr;
    }
    const int g = m.A(1) ? 1 : m.A(2) ? 2 : 3;
    p.t.push_back({g == 1 ? Jeton::kNum : g == 2 ? Jeton::kId : Jeton::kOp, m.S(g), m.Debut(g), m.Fin()});
    i = m.Fin();
  }
  if (p.t.empty()) return nullptr;
  PNoeud n = p.Expr();
  return !p.echec && p.i == p.t.size() ? std::move(n) : nullptr;
}

using Jetons = std::vector<std::string>;
struct Programme {
  std::string type;
  Jetons j;
};
using PProgramme = std::shared_ptr<const Programme>;

PProgramme Prog(std::string type, Jetons j) { return std::make_shared<Programme>(Programme{std::move(type), std::move(j)}); }
Jetons Plus(Jetons a, const Jetons& b, std::initializer_list<const char*> fin = {}) {
  a.insert(a.end(), b.begin(), b.end());
  a.insert(a.end(), fin.begin(), fin.end());
  return a;
}
uint32_t Bits(float f) {
  uint32_t b;
  std::memcpy(&b, &f, 4);
  return b;
}
float DeBits(uint32_t b) {
  float f;
  std::memcpy(&f, &b, 4);
  return f;
}
bool ConstanteNonNulle(const Jetons& j) {  // _pre_nonzero_const
  if (j.empty()) return false;
  if (j[0] == "S83.3" && (j.size() == 1 || (j.size() == 2 && j[1] == "fneg"))) return true;
  if (j.size() != 1 || j[0][0] != 'K') return false;
  const uint32_t b = uint32_t(std::strtoul(j[0].c_str() + 1, nullptr, 16));
  return (b & 0x7FFFFFFF) != 0 && (b & 0x7F800000) != 0 && (b & 0x7F800000) != 0x7F800000;
}
bool NombreEntier(const std::string& v, uint64_t& n) {  // \d+u?
  const size_t f = v.find_first_not_of("0123456789");
  if (v.empty() || f == 0 || !(f == npos || (v[f] == 'u' && f + 1 == v.size()))) return false;
  n = std::strtoull(v.c_str(), nullptr, 10);
  return true;
}

struct Contexte {  // _PreCtx
  std::unordered_map<std::string, std::string> types;  // vide : pas une définition unique
  std::unordered_map<std::string, PNoeud> defs;
  std::map<std::pair<std::string, bool>, PProgramme> memo;
  bool ext = false;

  // Le programme (type, opérations) de n quand il ne dépend que des constantes et que le processeur le calcule exactement.
  PProgramme De(const Noeud& n, const std::string& parent = "") {
    switch (n.k) {
      case Noeud::kParen: return De(*n.a[0], parent);
      case Noeud::kNum: {
        const std::string& v = n.v;
        if (v.back() == 'u') return Prog("uint", {fmt::format("K{:x}", uint32_t(std::strtoull(v.c_str(), nullptr, 10)))});
        if (v.find_first_of(".eE") != npos) {
          const double d = std::strtod(v.c_str(), nullptr);
          const float f = float(d);
          return double(f) == d ? Prog("float", {fmt::format("K{:x}", Bits(f))}) : nullptr;
        }
        return Prog("int", {fmt::format("K{:x}", uint32_t(std::strtoull(v.c_str(), nullptr, 10)))});
      }
      case Noeud::kId: {
        if (n.v == "true" || n.v == "false") return Prog("bool", {n.v == "true" ? "K1" : "K0"});
        const auto d = defs.find(n.v);
        if (d == defs.end()) return nullptr;
        const auto cle = std::make_pair(n.v, ext);
        const auto it = memo.find(cle);
        if (it != memo.end()) return it->second;
        memo[cle] = nullptr;  // cycles
        PProgramme r = De(*d->second);
        const auto ty = types.find(n.v);
        if (r && (ty == types.end() || ty->second != r->type)) r = nullptr;
        return memo[cle] = r;
      }
      case Noeud::kMem: return Uniforme(n);
      case Noeud::kIdx: return nullptr;
      case Noeud::kUn: {
        const PProgramme x = De(*n.a[0], n.v == "-" ? "-" : "");
        if (!x) return nullptr;
        const bool entier = x->type == "int" || x->type == "uint";
        if (n.v == "-" && x->type == "float") return Prog("float", Plus(x->j, {}, {"fneg"}));
        if (n.v == "-" && entier) return Prog(x->type, Plus({"K0"}, x->j, {"isub"}));
        if (n.v == "!" && x->type == "bool") return Prog("bool", Plus(x->j, {}, {"bnot"}));
        if (n.v == "~" && entier) return Prog(x->type, Plus(x->j, {}, {"inot"}));
        return nullptr;
      }
      case Noeud::kBin: return Binaire(n, parent);
      case Noeud::kTern: {
        const PProgramme c = De(*n.a[0]), x = De(*n.a[1], parent), y = De(*n.a[2], parent);
        if (!c || !x || !y || c->type != "bool" || x->type != y->type) return nullptr;
        return Prog(x->type, Plus(Plus(c->j, x->j), y->j, {"sel"}));
      }
      case Noeud::kCall: return Appel(n, parent);
    }
    return nullptr;
  }

  static PProgramme Uniforme(const Noeud& n) {  // _pre_uniform_index
    const size_t c = sv("xyzw").find(n.v);
    if (n.v.size() != 1 || c == sv::npos) return nullptr;
    const Noeud& ix = *n.a[0];
    if (ix.k != Noeud::kIdx || ix.a[0]->k != Noeud::kMem || ix.a[0]->v != "v" || ix.a[0]->a[0]->k != Noeud::kId) return nullptr;
    uint64_t reg;
    if (ix.a[1]->k != Noeud::kNum || !NombreEntier(ix.a[1]->v, reg)) return nullptr;
    const std::string& bloc = ix.a[0]->a[0]->v;
    if (bloc == "g_UboPixel" && reg < 256) return Prog("float", {fmt::format("P{}.{}", reg, c)});
    if (bloc == "g_UboShared" && reg < 97) return Prog("uint", {fmt::format("S{}.{}", reg, c)});
    return nullptr;
  }

  PProgramme Binaire(const Noeud& n, const std::string& parent) {
    const std::string& op = n.v;
    const PProgramme a = De(*n.a[0], op), b = De(*n.a[1], op);
    if (!a || !b || a->type != b->type) return nullptr;
    const bool somme = parent == "+" || parent == "-";
    const auto avec = [&](const char* type, const char* o) { return Prog(type, Plus(a->j, b->j, {o})); };
    static const std::unordered_map<std::string, std::array<const char*, 3>> kCompare = {
        {"<", {"flt", "slt", "ult"}},  {"<=", {"fle", "sle", "ule"}}, {">", {"fgt", "sgt", "ugt"}},
        {">=", {"fge", "sge", "uge"}}, {"==", {"feq", "ieq", "ieq"}}, {"!=", {"fne", "ine", "ine"}}};
    const auto cmp = kCompare.find(op);
    if (a->type == "float") {
      if (op == "+") return avec("float", "fadd");
      if (op == "-") return avec("float", "fsub");
      if (op == "*") return somme ? nullptr : avec("float", "fmul");  // le GPU peut le fondre avec la somme
      if (cmp != kCompare.end()) return avec("bool", cmp->second[0]);
      if (op != "/") return nullptr;
      const bool un = a->j.size() == 1 && a->j[0] == "K3f800000";
      if (b->j.size() == 1 && b->j[0][0] == 'K') {
        const float bv = DeBits(uint32_t(std::strtoul(b->j[0].c_str() + 1, nullptr, 16)));
        if (bv == 0.0f || bv != bv || bv == __builtin_inff() || bv == -__builtin_inff()) return nullptr;
        const uint32_t rb = Bits(float(1.0 / double(bv)));
        if ((rb & 0x7F800000) == 0 || un || somme) return nullptr;
        return Prog("float", Plus(a->j, {fmt::format("K{:x}", rb)}, {"fmul"}));
      }
      if (!ext) return nullptr;
      if (un) return Prog("float", Plus(b->j, {}, {"frcp"}));
      if (somme) return nullptr;
      return Prog("float", Plus(a->j, b->j, {"frcp", "fmul"}));
    }
    if (a->type == "uint" || a->type == "int") {
      static const std::unordered_map<std::string, const char*> kOps = {{"+", "iadd"}, {"-", "isub"}, {"*", "imul"},
                                                                        {"&", "iand"}, {"|", "ior"},  {"^", "ixor"}};
      const auto it = kOps.find(op);
      if (it != kOps.end()) return avec(a->type.c_str(), it->second);
      if (op == "<<" || op == ">>") {
        const Noeud& d = n.a[1]->k == Noeud::kParen ? *n.a[1]->a[0] : *n.a[1];
        uint64_t decal;
        if (d.k != Noeud::kNum || !NombreEntier(d.v, decal) || decal >= 32) return nullptr;
        return avec(a->type.c_str(), op == "<<" ? "ishl" : a->type == "uint" ? "ushr" : "sshr");
      }
      if (cmp != kCompare.end()) return avec("bool", cmp->second[a->type == "uint" ? 2 : 1]);
      return nullptr;
    }
    if (a->type == "bool") {
      if (op == "&&") return avec("bool", "band");
      if (op == "||") return avec("bool", "bor");
      if (op == "==") return avec("bool", "ieq");
      if (op == "!=" || op == "^^") return avec("bool", "ine");
    }
    return nullptr;
  }

  PProgramme Appel(const Noeud& n, const std::string& parent) {
    const std::string& f = n.v;
    if (f == "dk_sel" && n.a.size() == 3) {
      const PProgramme c = De(*n.a[0]), x = De(*n.a[1], parent), y = De(*n.a[2], parent);
      if (!c || !x || !y || c->type != "bool" || x->type != "float" || y->type != "float") return nullptr;
      return Prog("float", Plus(Plus(c->j, x->j), y->j, {"sel"}));
    }
    if (ext && (f == "min" || f == "max") && n.a.size() == 2) {
      const PProgramme x = De(*n.a[0], f), y = De(*n.a[1], f);
      if (!x || !y || x->type != "float" || y->type != "float" || !(ConstanteNonNulle(x->j) || ConstanteNonNulle(y->j)))
        return nullptr;
      return Prog("float", Plus(x->j, y->j, {f == "min" ? "fmin" : "fmax"}));
    }
    if (ext && f == "clamp" && n.a.size() == 3) {
      const PProgramme x = De(*n.a[0], f), lo = De(*n.a[1], f), hi = De(*n.a[2], f);
      if (!x || !lo || !hi || x->type != "float" || lo->type != "float" || hi->type != "float" ||
          !(ConstanteNonNulle(lo->j) && ConstanteNonNulle(hi->j)))
        return nullptr;
      return Prog("float", Plus(Plus(x->j, lo->j, {"fmax"}), hi->j, {"fmin"}));
    }
    if (n.a.size() != 1) return nullptr;
    const PProgramme x = De(*n.a[0], f);
    if (!x) return nullptr;
    const std::string& t = x->type;
    if (f == "float") return t == "float" ? x : Prog("float", Plus(x->j, {}, {t == "uint" ? "u2f" : t == "int" ? "i2f" : "b2f"}));
    if (f == "uint" || f == "int") return t == "float" ? Prog(f, Plus(x->j, {}, {f == "uint" ? "f2u" : "f2i"})) : Prog(f, x->j);
    if (f == "bool") return t == "bool" ? x : nullptr;
    if ((f == "uintBitsToFloat" && t == "uint") || (f == "intBitsToFloat" && t == "int")) return Prog("float", x->j);
    if (f == "floatBitsToUint" && t == "float") return Prog("uint", x->j);
    if (f == "floatBitsToInt" && t == "float") return Prog("int", x->j);
    if (t == "float" && (f == "floor" || f == "ceil" || f == "trunc" || f == "abs"))
      return Prog("float", Plus(x->j, {}, {f == "abs" ? "fabs" : f.c_str()}));
    return nullptr;
  }

  void Relever(const std::string& t) {  // _pre_types
    static const Motif kDefinition(R"(^\s*(float|uint|int|bool) (_\d+) = (.+);$)", kLignes);
    static const Motif kDeclaration(
        R"(^\s*(?:float|uint|int|bool|vec[234]|uvec[234]|ivec[234]|bvec[234]) (_\d+);$)", kLignes);
    static const Motif kAffectation(R"(^\s*(_\d+)(?:\.\w+)? = )", kLignes);
    const auto annuler = [&](const std::string& v) {
      types[v].clear();
      defs.erase(v);
    };
    for (const auto& m : kDefinition.Toutes(t)) {
      const std::string v = m.S(2);
      if (types.count(v)) {
        annuler(v);
        continue;
      }
      types[v] = m.S(1);
      if (PNoeud d = Analyser(m[3])) defs[v] = std::move(d);
    }
    for (const auto& m : kDeclaration.Toutes(t)) annuler(m.S(1));
    for (const auto& m : kAffectation.Toutes(t)) annuler(m.S(1));
  }
};

struct Places {  // les emplacements d'un jeu de registres
  size_t limite;
  int registre;
  std::vector<PProgramme> liste;
  std::map<std::string, size_t> cles;

  std::string Lire(const PProgramme& p) {
    std::string cle = p->type;
    for (const auto& j : p->j) cle += " " + j;
    auto it = cles.find(cle);
    if (it == cles.end()) {
      if (liste.size() >= limite) return {};
      it = cles.emplace(cle, liste.size()).first;
      liste.push_back(p);
    }
    const std::string v = fmt::format("g_UboPixel.v[{}u].{}", registre + it->second / 4, "xyzw"[it->second % 4]);
    if (p->type == "float") return v;
    if (p->type == "uint") return "floatBitsToUint(" + v + ")";
    if (p->type == "int") return "floatBitsToInt(" + v + ")";
    return "(floatBitsToUint(" + v + ") != 0u)";
  }
  std::string EnTete() const {
    std::string s;
    for (const auto& p : liste) {
      s += s.empty() ? "" : ";";
      s += p->type == "float" ? "f" : "u";
      for (const auto& j : p->j) s += "," + j;
    }
    return s;
  }
};

}  // namespace

std::string PreShader(const std::string& texte) {
  size_t a, b;
  if (Contient(texte, "g_ssasrPre") || !Contient(texte, "g_UboPixel") || !CorpsMain(texte, a, b)) return texte;
  static const Motif kAffectation(
      R"(^(\s*(?:(?:float|uint|int|bool|vec[234]|uvec[234]|ivec[234]|bvec[234]) )?_[\w.]+ = )(.+);$)");
  Contexte ctx;
  ctx.Relever(texte);
  Places un{32, 257, {}, {}}, deux{28, 265, {}, {}};
  const auto vaut = [](const Noeud& n, const PProgramme& p) {
    static const std::unordered_set<std::string> kChers = {
        "fadd", "fsub", "fmul", "flt", "fle", "fgt", "fge", "feq", "fne", "f2u", "f2i",
        "u2f", "i2f", "b2f", "floor", "ceil", "trunc", "sel", "frcp", "fmin", "fmax"};
    if (!p || (n.k == Noeud::kUn && n.v == "-")) return false;
    if (n.k == Noeud::kCall && (n.v == "abs" || n.v == "uintBitsToFloat" || n.v == "floatBitsToUint")) return false;
    return std::any_of(p->j.begin(), p->j.end(), [](const std::string& j) { return kChers.count(j) != 0; });
  };
  using Juge = decltype(vaut);  // hors de la structure : GCC refuse que « vaut » y change de sens
  struct Reecriture {
    Contexte& ctx;
    Places &un, &deux;
    const std::string& droite;
    Juge& vaut;
    std::string Refaire(const Noeud& n) {
      std::string s;
      size_t at = n.s;
      for (const auto& c : n.a) {
        s.append(droite, at, c->s - at);
        s += De(*c, n.k == Noeud::kBin || n.k == Noeud::kUn || n.k == Noeud::kCall ? n.v : "");
        at = c->e;
      }
      s.append(droite, at, n.e - at);
      return s;
    }
    std::string De(const Noeud& n, const std::string& parent) {
      if (n.k == Noeud::kParen) return "(" + De(*n.a[0], parent) + ")";
      if (n.k == Noeud::kBin || n.k == Noeud::kTern || n.k == Noeud::kCall || n.k == Noeud::kUn) {
        ctx.ext = false;
        if (const PProgramme r = ctx.De(n, parent); vaut(n, r))
          if (const std::string lu = un.Lire(r); !lu.empty()) return ChoixSoleil("g_ssasrPre", lu, droite.substr(n.s, n.e - n.s));
        ctx.ext = true;
        const PProgramme r2 = ctx.De(n, parent);
        ctx.ext = false;
        if (vaut(n, r2) && std::any_of(r2->j.begin(), r2->j.end(), [](const std::string& j) {
              return j == "frcp" || j == "fmin" || j == "fmax";
            }))
          if (const std::string lu = deux.Lire(r2); !lu.empty()) return ChoixSoleil("g_ssasrPre2", lu, Refaire(n));
      }
      return Refaire(n);
    }
  };
  std::string corps;
  bool premiere = true;
  for (const std::string& ligne : interne::Lignes(texte.substr(a, b - a))) {
    if (!premiere) corps += '\n';
    premiere = false;
    const std::string rognee = Rogner(ligne);
    Prise m;
    PNoeud racine;
    if (ligne.find(';') == npos || rognee.compare(0, 2, "//") == 0 || rognee.compare(0, 1, "#") == 0 || !kAffectation.Ici(ligne, m) ||
        !(racine = Analyser(m[2]))) {
      corps += ligne;
      continue;
    }
    const std::string droite = m.S(2);
    corps += m.S(1) + Reecriture{ctx, un, deux, droite, vaut}.De(*racine, "") + ";";
  }
  if (un.liste.empty() && deux.liste.empty()) return texte;
  std::string t = texte.substr(0, a) + corps + texte.substr(b);
  static const Motif kTaille(R"(vec4 v\[(\d+)\];(\s*\}\s*g_UboPixel;))");
  const int haut = deux.liste.empty() ? 257 + 8 : 265 + 7;
  t = kTaille.Remplacer(t, [&](const Prise& m) { return fmt::format("vec4 v[{}];{}", std::max(Entier(m[1]), haut), m[2]); }, nullptr, 1);
  static const Motif kEnTete(R"(^// banjo-dk [^\n]*)", kLignes);
  const auto en_tete = [&](const std::string& champ) {
    t = kEnTete.Remplacer(t, [&](const Prise& m) { return m.S(0) + " " + champ; }, nullptr, 1);
  };
  std::string decl;
  if (!un.liste.empty()) {
    en_tete("pre=" + un.EnTete());
    decl += Constante(1406) + "const bool g_ssasrPre = SPIRV_CROSS_CONSTANT_ID_1406 != 0u;\n";
  }
  if (!deux.liste.empty()) {
    en_tete("prx=" + deux.EnTete());
    decl += Constante(1408) + "const bool g_ssasrPre2 = SPIRV_CROSS_CONSTANT_ID_1408 != 0u;\n";
  }
  return FinSoleil(InsertGlobals(t, decl));
}

std::string FltNeg(const std::string& t) {
  static const Motif kMax(R"(\bfloat (_\d+) = uintBitsToFloat\(g_UboShared\.v\[83u\]\.w\);)");
  static const Motif kBloc(R"(\bv\[97\];\s*\}\s*g_UboShared;)");
  Prise m;
  if (Contient(t, "g_ssasrFltNeg") || !kMax.Chercher(t, m) || !kBloc.Dans(t)) return t;
  const std::string moins = "-" + m.S(1);
  const bool pixel = !AGlPosition(t);
  const std::string par = ChoixSoleil("g_ssasrFltNeg", "uintBitsToFloat(g_UboShared.v[94u].w)", moins, pixel);
  // (?<=[(,=?:] )-VAR\b(?!\.)|(?<=\()-VAR\b(?!\.)
  std::string s;
  size_t i = 0;
  for (size_t p = t.find(moins); p != npos; p = t.find(moins, p + 1)) {
    const size_t f = p + moins.size();
    if (f < t.size() && (Mot(t[f]) || t[f] == '.')) continue;
    const bool avant = p >= 1 && (t[p - 1] == '(' || (p >= 2 && t[p - 1] == ' ' && sv("(,=?:").find(t[p - 2]) != sv::npos));
    if (!avant) continue;
    s.append(t, i, p - i);
    s += par;
    i = f;
  }
  if (i == 0) return t;
  s.append(t, i);
  s = InsertGlobals(s, Constante(1403) + "const bool g_ssasrFltNeg = SPIRV_CROSS_CONSTANT_ID_1403 != 0u;\n");
  return pixel ? FinSoleil(s) : s;
}

std::string Clamp7e3(const std::string& t) {
  static const Motif kSortie(R"(layout\(location = (\d)\) out vec4 (out_var_SV_Target\d+)\s*;)");
  static const Motif kRetour(R"((?<![\w.])return;)");
  size_t a, b;
  if (DeclareConstante(t, 990) || !CorpsMain(t, a, b)) return t;
  std::string code;
  for (const auto& m : kSortie.Toutes(t))
    if (Entier(m[1]) < 4) code += fmt::format("if (((g_ult7e3 >> {0}u) & 1u) != 0u) {{ {1} = dk_clamp7e3({1}); }} ", m[1], m[2]);
  if (code.empty()) return t;
  const std::string corps =
      RognerFin(kRetour.Remplacer(sv(t).substr(a, b - a), [&](const Prise&) { return "{ " + code + "return; }"; })) + "\n    " +
      RognerFin(code) + "\n";
  // nan7e3 (port 538) compris : le NaN devient 0 par clamp lui-même.
  static constexpr sv kFonction =
      "vec4 dk_clamp7e3(vec4 c)\n{\n    // pgr3 nan7e3: NaN -> 0 by the clamp itself (FMNMX / .SAT)\n"
      "    return vec4(clamp(c.xyz, vec3(0.0), vec3(31.875)), clamp(c.w, 0.0, 1.0));\n}\n\n";
  return InsertGlobals(AvantMain(t.substr(0, a) + corps + t.substr(b), std::string(kFonction)),
                       Constante(990) + "const uint g_ult7e3 = SPIRV_CROSS_CONSTANT_ID_990;\n");
}

std::string PwlExact(const std::string& texte) {
  static const Motif kLecture(
      R"(float (_\d+) = clamp\((_\d+(?:\.[xyzw])?), 0\.0, 1\.0\);\s*)"
      R"(bool (_\d+) = \1 >= 0\.3764705955982208251953125;\s*)"
      R"(bool (_\d+) = \1 >= 0\.752941191196441650390625;\s*)"
      R"(bool (_\d+) = \1 >= 0\.2509804069995880126953125;\s*)"
      R"(float (_\d+) = dk_sel\(\3, \(dk_sel\(\4, 0\.0078125, 0\.00390625\)\), \(dk_sel\(\5, 0\.001953125, 0\.0009765625\)\)\);\s*)"
      R"(float (_\d+) = \(\(\1 \* 261120\.0\) \* \6\) \+ \(dk_sel\(\3, \(dk_sel\(\4, \(-1024\.0\), \(-256\.0\)\)\), \(dk_sel\(\5, \(-64\.0\), 0\.0\)\)\)\);)");
  static const Motif kEcriture(
      R"(vec3 (_\d+) = clamp\(([^;]+), vec3\(0\.0\), vec3\(1\.0\)\) \* 1024\.0;\s*)"
      R"(vec3 (_\d+) = mix\(mix\(mix\(\1, \(\1 \+ vec3\(64\.0\)\) \* vec3\(0\.5\), greaterThanEqual\(\1, vec3\(64\.0\)\)\), )"
      R"(\(\1 \+ vec3\(256\.0\)\) \* vec3\(0\.25\), greaterThanEqual\(\1, vec3\(128\.0\)\)\), )"
      R"(\(\1 \+ vec3\(1024\.0\)\) \* vec3\(0\.125\), greaterThanEqual\(\1, vec3\(512\.0\)\)\) \* )"
      R"(vec3\(0\.0039215688593685626983642578125\);)");
  bool lu = false, ecrit = false;
  std::string t = texte;
  if (Contient(t, "261120.0") && !Contient(t, "dk_pwl_dec_exact") && !Contient(t, "dk_pwl_srgb")) {
    // Les usages de chaque variable, comptés une fois : un remplacement n'en change que pour ses propres variables.
    static const Motif kVariable(R"(\b_\d+\b)");
    std::unordered_map<std::string, int> usages;
    for (const auto& m : kVariable.Toutes(t)) ++usages[m.S(0)];
    struct Bloc {
      std::string tout, de, vers, usage, valeur;
    };
    std::vector<Bloc> blocs;
    for (const auto& m : kLecture.Toutes(t)) {
      const std::string s = m.S(6), v = m.S(7);
      const std::string usage = "((" + v + " + trunc(" + v + " * " + s + ")) * 0.000977517105638980865478515625)";
      if (!Contient(t, usage)) continue;
      if (usages[m.S(1)] != 5 || usages[m.S(3)] != 3 || usages[m.S(4)] != 3 || usages[m.S(5)] != 3 || usages[s] != 3 || usages[v] != 3)
        continue;
      blocs.push_back({m.S(0), "", "float " + v + " = dk_pwl_dec_exact(" + m.S(2) + ");", usage, v});
    }
    for (const Bloc& x : blocs) {
      t = Remplacer(t, x.tout, x.vers, 1);
      t = Remplacer(t, x.usage, x.valeur, 1);
      lu = true;
    }
  }
  if (Contient(t, "greaterThanEqual(") && Contient(t, "0.0039215688593685626983642578125") && !Contient(t, "dk_pwl_enc_exact"))
    t = kEcriture.Remplacer(t, [&](const Prise& m) {
      if (CompterMots(t, m[1]) != 8) return m.S(0);
      ecrit = true;
      return fmt::format("vec3 {} = dk_pwl_enc_exact({});", m[3], m[2]);
    });
  if (!lu && !ecrit) return texte;
  const std::string s = AvantMain(t, std::string(lu ? kPwlLecture : "") + (ecrit ? kPwlEcriture : ""));
  return s != t ? s : texte;
}

std::string RawVin(const std::string& t) {
  static const Motif kVin(R"(^// banjo-dk .*\bvin=([0-9,]+))", kLignes);
  static const Motif kEntree(R"(^layout\(location = (\d+)\) in (\w+) (in_var_\w+);)", kLignes);
  static constexpr sv kMain = "\nvoid main()\n{\n";
  Prise m;
  if (Contient(t, "dk_vin(") || !kVin.Chercher(t, m)) return t;
  std::vector<int> vin;
  for (sv r = m[1]; !r.empty();) {
    const size_t v = std::min(r.find(','), r.size());
    vin.push_back(Entier(r.substr(0, v)));
    r.remove_prefix(std::min(v + 1, r.size()));
  }
  const auto trouvees = kEntree.Toutes(t);
  std::vector<int> places;
  for (const auto& e : trouvees) places.push_back(Entier(e[1]));
  std::sort(places.begin(), places.end());
  bool suite = places.size() == vin.size();
  for (size_t k = 0; suite && k < places.size(); ++k) suite = places[k] == int(k);
  if (vin.size() < 3 || vin.size() + 8 > 32 || !suite) return t;
  std::vector<std::pair<int, std::string>> entrees;
  for (const auto& e : trouvees)
    if (e[2] == "vec4") entrees.emplace_back(vin[size_t(Entier(e[1]))], e.S(3));
  const size_t at = t.find(kMain);
  if (entrees.size() < 3 || at == npos) return t;
  std::string corps = t.substr(at);
  const std::string avant = t.substr(0, at);
  for (const auto& e : entrees)
    if (CompterMots(avant, e.second) != 1) return t;
  auto triees = entrees;
  std::sort(triees.begin(), triees.end());
  std::string decl, lire;
  for (const auto& e : triees)
    decl += Constante(1430 + e.first) + fmt::format("const uint g_rv{} = SPIRV_CROSS_CONSTANT_ID_{};\n", e.first, 1430 + e.first);
  for (int r = 0; r < 8; ++r) decl += fmt::format("layout(location = {}) in uvec4 dk_raw{};\n", int(vin.size()) + r, r);
  for (const auto& [l, n] : entrees) {
    corps = RemplacerMot(corps, n, fmt::format("dk_i{}", l));
    lire += fmt::format("    vec4 dk_i{0};\n    if (g_rv{0} != 0u)\n    {{\n        dk_i{0} = dk_vin(g_rv{0});\n    }}\n    else\n    {{\n"
                        "        dk_i{0} = {1};\n    }}\n", l, n);
  }
  return avant + "\n" + decl + kRawVin + corps.substr(0, kMain.size()) + lire + corps.substr(kMain.size());
}

std::string Invariant(const std::string& t) {
  if (Contient(t, "invariant gl_Position") || !AGlPosition(t)) return t;
  return InsertGlobals(t, "invariant gl_Position;");
}

std::string EarlyZ(const std::string& t) {
  if (!Contient(t, "discard") || Contient(t, "gl_FragDepth") || DeclareConstante(t, 909)) return t;
  return InsertGlobals(t, "#ifndef SPIRV_CROSS_CONSTANT_ID_909\n#define SPIRV_CROSS_CONSTANT_ID_909 0u\n#define DK_EARLY_Z 0\n"
                          "#else\n#define DK_EARLY_Z 1\n#endif\n#if DK_EARLY_Z\nlayout(early_fragment_tests) in;\n#endif\n");
}

}  // namespace opdarkness::passes_glsl
