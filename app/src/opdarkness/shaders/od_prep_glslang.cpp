// opdarkness - préparation du HLSL de XenosRecomp pour glslang : portage à l'identique de tools/prep_glslang.py
// (le script dit pourquoi chaque transformation). Sans std::regex : appelé pour chaque shader traduit sur la console.

#include "od_prep_glslang.h"

#include <cctype>

namespace opdarkness::glslang_prep {
namespace {

bool CarMot(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

// vk::RawBufferLoad<T>(...) -> ((T)0), parenthèses équilibrées.
std::string SansLecturesBrutes(std::string_view t) {
  static constexpr std::string_view kMotif = "vk::RawBufferLoad<";
  std::string sortie;
  sortie.reserve(t.size());
  size_t i = 0;
  while (true) {
    size_t m = t.find(kMotif, i);
    while (m != std::string_view::npos) {
      // Le motif Python demande un type (\w+) puis ">(".
      size_t j = m + kMotif.size(), k = j;
      while (k < t.size() && CarMot(t[k])) ++k;
      if (k > j && k + 1 < t.size() && t[k] == '>' && t[k + 1] == '(') break;
      m = t.find(kMotif, m + 1);
    }
    if (m == std::string_view::npos) {
      sortie.append(t.substr(i));
      return sortie;
    }
    sortie.append(t.substr(i, m - i));
    const size_t debut_type = m + kMotif.size();
    size_t fin_type = debut_type;
    while (CarMot(t[fin_type])) ++fin_type;
    size_t j = fin_type + 2;
    int niveau = 1;
    while (niveau && j < t.size()) {
      if (t[j] == '(') ++niveau;
      if (t[j] == ')') --niveau;
      ++j;
    }
    sortie += "((";
    sortie.append(t.substr(debut_type, fin_type - debut_type));
    sortie += ")0)";
    i = j;
  }
}

// (1ull << n) -> (n < 32 ? (1u << n) : 0u)
std::string SansDecalages64(std::string_view t) {
  static constexpr std::string_view kMotif = "(1ull << ";
  std::string sortie;
  sortie.reserve(t.size());
  size_t i = 0;
  for (size_t m; (m = t.find(kMotif, i)) != std::string_view::npos;) {
    size_t j = m + kMotif.size(), k = j;
    while (k < t.size() && CarMot(t[k])) ++k;
    if (k == j || k >= t.size() || t[k] != ')') {
      sortie.append(t.substr(i, m + 1 - i));
      i = m + 1;
      continue;
    }
    const std::string_view n = t.substr(j, k - j);
    sortie.append(t.substr(i, m - i));
    sortie += "(";
    sortie += n;
    sortie += " < 32 ? (1u << ";
    sortie += n;
    sortie += ") : 0u)";
    i = k + 1;
  }
  sortie.append(t.substr(i));
  return sortie;
}

// Mot entier (\b de Python : bornes entre un caractère de mot et un autre).
std::string RemplacerMot(std::string_view t, std::string_view mot, std::string_view par) {
  std::string sortie;
  sortie.reserve(t.size() + 64);
  size_t i = 0;
  for (size_t m; (m = t.find(mot, i)) != std::string_view::npos;) {
    const bool avant = m == 0 || !CarMot(t[m - 1]);
    const bool apres = m + mot.size() >= t.size() || !CarMot(t[m + mot.size()]);
    sortie.append(t.substr(i, m - i));
    if (avant && apres) {
      sortie.append(par);
    } else {
      sortie.append(mot);
    }
    i = m + mot.size();
  }
  sortie.append(t.substr(i));
  return sortie;
}

bool EstBlanc(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

size_t SauterBlancs(std::string_view t, size_t i) {
  while (i < t.size() && EstBlanc(t[i])) ++i;
  return i;
}

size_t SauterMot(std::string_view t, size_t i) {
  while (i < t.size() && CarMot(t[i])) ++i;
  return i;
}

bool Commence(std::string_view t, size_t i, std::string_view mot) { return t.substr(i, mot.size()) == mot; }

// Les mots d'un texte séparés par des blancs, joints par une espace (' '.join(s.split()) de Python).
std::string Normaliser(std::string_view s) {
  std::string sortie;
  size_t i = SauterBlancs(s, 0);
  while (i < s.size()) {
    size_t j = i;
    while (j < s.size() && !EstBlanc(s[j])) ++j;
    if (!sortie.empty()) sortie += ' ';
    sortie.append(s.substr(i, j - i));
    i = SauterBlancs(s, j);
  }
  return sortie;
}

// En début de ligne, une fonction qui renvoie une texture ou un échantillonneur :
//   ^((?:RW)?Texture\w*<[\w ,]+>|SamplerState)\s+(\w+)\(([^)]*)\)\s*\{\s*return\s+(.*?);\s*\}
// Rend la fin de la correspondance (0 sinon), le nom, les paramètres et le corps.
size_t FonctionTexture(std::string_view t, size_t i, std::string_view& nom, std::string_view& params,
                       std::string_view& corps) {
  size_t k = i;
  if (Commence(t, k, "SamplerState")) {
    k += 12;
  } else {
    if (Commence(t, k, "RW")) k += 2;
    if (!Commence(t, k, "Texture")) return 0;
    k = SauterMot(t, k + 7);
    if (k >= t.size() || t[k] != '<') return 0;
    const size_t debut = ++k;
    while (k < t.size() && (CarMot(t[k]) || t[k] == ' ' || t[k] == ',')) ++k;
    if (k == debut || k >= t.size() || t[k] != '>') return 0;
    ++k;
  }
  const size_t apres_type = k;
  k = SauterBlancs(t, k);
  if (k == apres_type) return 0;
  const size_t debut_nom = k;
  k = SauterMot(t, k);
  if (k == debut_nom || k >= t.size() || t[k] != '(') return 0;
  nom = t.substr(debut_nom, k - debut_nom);
  const size_t debut_params = ++k;
  while (k < t.size() && t[k] != ')') ++k;
  if (k >= t.size()) return 0;
  params = t.substr(debut_params, k - debut_params);
  k = SauterBlancs(t, k + 1);
  if (k >= t.size() || t[k] != '{') return 0;
  k = SauterBlancs(t, k + 1);
  if (!Commence(t, k, "return")) return 0;
  k += 6;
  const size_t apres_return = k;
  k = SauterBlancs(t, k);
  if (k == apres_return) return 0;
  for (size_t p = t.find(';', k); p != std::string_view::npos; p = t.find(';', p + 1)) {
    const size_t q = SauterBlancs(t, p + 1);
    if (q < t.size() && t[q] == '}') {
      corps = t.substr(k, p - k);
      return q + 1;
    }
  }
  return 0;
}

// Les fonctions qui renvoient une texture deviennent des macros (glslang plante sur un objet texture rendu par une
// fonction) : #define NOM(p1, p2) corps.
std::string MacrosTextures(std::string_view t) {
  std::string sortie;
  sortie.reserve(t.size());
  size_t copie = 0;
  for (size_t i = 0; i < t.size();) {
    std::string_view nom, params, corps;
    if (const size_t fin = FonctionTexture(t, i, nom, params, corps)) {
      sortie.append(t.substr(copie, i - copie));
      sortie += "#define ";
      sortie.append(nom);
      sortie += '(';
      bool premier = true;
      for (size_t a = 0; a <= params.size();) {
        size_t b = params.find(',', a);
        if (b == std::string_view::npos) b = params.size();
        const std::string mots = Normaliser(params.substr(a, b - a));
        if (!mots.empty()) {
          if (!premier) sortie += ", ";
          premier = false;
          const size_t espace = mots.rfind(' ');
          sortie += mots.substr(espace == std::string::npos ? 0 : espace + 1);
        }
        a = b + 1;
      }
      sortie += ") ";
      sortie += Normaliser(corps);
      copie = i = fin;
    }
    // ^ ne correspond qu'en début de ligne : reprendre à la ligne suivante.
    const size_t nl = t.find('\n', i);
    if (nl == std::string_view::npos) break;
    i = nl + 1;
  }
  sortie.append(t.substr(copie));
  return sortie;
}

// ^([ \t]+)const (?=\w) -> \1 : le « const » des variables locales (indentées).
std::string SansConstLocaux(std::string_view t) {
  std::string sortie;
  sortie.reserve(t.size());
  size_t copie = 0;
  for (size_t i = 0; i < t.size();) {
    size_t k = i;
    while (k < t.size() && (t[k] == ' ' || t[k] == '\t')) ++k;
    if (k > i && Commence(t, k, "const ") && k + 6 < t.size() && CarMot(t[k + 6])) {
      sortie.append(t.substr(copie, k - copie));
      copie = k + 6;
    }
    const size_t nl = t.find('\n', i);
    if (nl == std::string_view::npos) break;
    i = nl + 1;
  }
  sortie.append(t.substr(copie));
  return sortie;
}

}  // namespace

// memExport (shader_common.h) sans boucle ni tableau : la version que la passe « expflat » de tools/deko3d_glsl_opt.py (port 1143)
// met dans le GLSL, écrite ici dans le HLSL. Mêmes mots aux mêmes adresses. Avec les boucles d'origine, déroulées à chaque écriture, la
// légalisation des 20 plus gros vertex shaders prenait à elle seule les trois quarts du temps de toute la traduction.
constexpr char kMemExport[] = R"(uint odExpSwap(uint v, uint endian)
{
    if (endian == 2u)
        return (v >> 24) | ((v >> 8) & 0xFF00u) | ((v << 8) & 0xFF0000u) | (v << 24);
    if (endian == 1u)
        return ((v >> 8) & 0x00FF00FFu) | ((v << 8) & 0xFF00FF00u);
    return (endian == 3u) ? ((v >> 16) | (v << 16)) : v;
}
uint odExpHalves(float a, float b) { return f32tof16(a) | (f32tof16(b) << 16); }
uint odExpPart(float v, uint width, bool isSigned, bool isInteger)
{
    uint mask = (1u << width) - 1u;
    if (!isInteger)
        v = round((isSigned ? clamp(v, -1.0, 1.0) : clamp(v, 0.0, 1.0)) * float(isSigned ? (mask >> 1) : mask));
    return uint(int(v)) & mask;
}
uint odExpWord(float v, bool isSigned, bool isInteger)
{
    if (isInteger)
        return isSigned ? uint(int(v)) : uint(max(v, 0.0));
    return isSigned ? uint(int(clamp(v, -1.0, 1.0) * 2147483648.0)) : uint(clamp(v, 0.0, 1.0) * 4294967296.0);
}
void memExport(float4 eA, float4 v, uint element, uint4 s0, uint4 s1, uint4 s2, uint4 s3)
{
    float first = eA.y - 8388608.0;
    float count = eA.w - 8388608.0;
    uint index = uint(first) + element;
    uint info = asuint(eA.z);
    uint format = (info >> 8) & 63u;
    uint endian = info & 7u;
    bool isSigned = (info & 65536u) != 0u;
    bool isInteger = (info & 131072u) != 0u;
    uint dwords = 0u;
    uint4 w = uint4(0u, 0u, 0u, 0u);
    if (format >= 36u && format <= 38u)
    {
        dwords = 1u << (format - 36u);
        w = asuint(v);
    }
    else if (format >= 33u && format <= 35u)
    {
        dwords = 1u << (format - 33u);
        w = uint4(odExpWord(v.x, isSigned, isInteger), odExpWord(v.y, isSigned, isInteger),
                  odExpWord(v.z, isSigned, isInteger), odExpWord(v.w, isSigned, isInteger));
    }
    else if (format == 31u || format == 32u)
    {
        dwords = format - 30u;
        w = uint4(odExpHalves(v.x, v.y), odExpHalves(v.z, v.w), 0u, 0u);
    }
    else if (format == 25u || format == 26u)
    {
        dwords = format - 24u;
        w = uint4(odExpPart(v.x, 16u, isSigned, isInteger) | (odExpPart(v.y, 16u, isSigned, isInteger) << 16),
                  odExpPart(v.z, 16u, isSigned, isInteger) | (odExpPart(v.w, 16u, isSigned, isInteger) << 16), 0u, 0u);
    }
    else if (format == 6u)
    {
        dwords = 1u;
        w.x = odExpPart(v.x, 8u, isSigned, isInteger) | (odExpPart(v.y, 8u, isSigned, isInteger) << 8) |
              (odExpPart(v.z, 8u, isSigned, isInteger) << 16) | (odExpPart(v.w, 8u, isSigned, isInteger) << 24);
    }
    else if (format == 7u)
    {
        dwords = 1u;
        w.x = odExpPart(v.x, 10u, isSigned, isInteger) | (odExpPart(v.y, 10u, isSigned, isInteger) << 10) |
              (odExpPart(v.z, 10u, isSigned, isInteger) << 20) | (odExpPart(v.w, 2u, isSigned, isInteger) << 30);
    }
    uint bytes = dwords * 4u;
    uint address = (asuint(eA.x) & 0x3FFFFFFFu) * 4u + index * bytes;
    uint past = address + bytes;
    bool in0 = address >= s0.x && past <= s0.x + s0.y;
    bool in1 = address >= s1.x && past <= s1.x + s1.y;
    bool in2 = address >= s2.x && past <= s2.x + s2.y;
    bool in3 = address >= s3.x && past <= s3.x + s3.y;
    if (first >= 0.0 && count >= 0.0 && index < uint(count) && dwords != 0u && endian <= 3u && (in0 || in1 || in2 || in3))
    {
        uint at = address + (in0 ? (s0.z - s0.x) : (in1 ? (s1.z - s1.x) : (in2 ? (s2.z - s2.x) : (s3.z - s3.x))));
        memExportStore(at, odExpSwap(w.x, endian));
        if (dwords > 1u)
            memExportStore(at + 4u, odExpSwap(w.y, endian));
        if (dwords > 2u)
        {
            memExportStore(at + 8u, odExpSwap(w.z, endian));
            memExportStore(at + 12u, odExpSwap(w.w, endian));
        }
    }
}
)";

// Les boucles « [unroll] for (uint i = 0; i < 4; i++) » du prélude, déroulées dans le texte : appelées à chaque lecture de texture ou
// de sommet, elles arrivaient par dizaines à la légalisation, qui refait toutes ses analyses pour en dérouler une.
std::string BouclesDeroulees(std::string t) {
  static constexpr std::string_view kBoucle = "[unroll] for (uint ";
  for (size_t p = 0; (p = t.find(kBoucle, p)) != std::string::npos;) {
    const size_t v = p + kBoucle.size(), v_fin = t.find(' ', v), ferme = t.find(')', v);
    const std::string var = t.substr(v, v_fin - v);
    std::string tete;  // sans les espaces ni les « u »
    for (size_t k = v_fin; k < ferme; ++k)
      if (t[k] != ' ' && t[k] != 'u') tete += t[k];
    if (tete != "=0;" + var + "<4;" + var + "++" && tete != "=0;" + var + "<4;++" + var) {
      p = ferme;
      continue;
    }
    const size_t debut = t.find_first_not_of(" \t\r\n", ferme + 1);
    size_t fin = debut;
    if (t[debut] == '{') {
      for (int niveau = 0;; ++fin) {
        niveau += (t[fin] == '{') - (t[fin] == '}');
        if (niveau == 0) break;
      }
      ++fin;
    } else {
      fin = t.find(';', debut) + 1;
    }
    const std::string corps = t.substr(debut, fin - debut);
    std::string deroule;
    for (const char* k : {"0u", "1u", "2u", "3u"}) deroule += RemplacerMot(corps, var, k) + "\n";
    t.replace(p, fin - p, deroule);
    p += deroule.size();
  }
  return t;
}

// De memExportElement à la fin de memExport.
std::string MemExportAPlat(const std::string& t) {
  const size_t a = t.find("uint memExportElement("), m = t.find("void memExport(", a);
  const size_t f = m == std::string::npos ? m : t.find("\n}\n", m);
  if (a == std::string::npos || f == std::string::npos) return t;
  return t.substr(0, a) + kMemExport + t.substr(f + 3);
}

std::string PreparerRenut(std::string_view hlsl) {
  // « $ » des noms de constantes des shaders compilés par D3DX ($diffuseMap) : DXC l'accepte, glslang non.
  std::string t;
  t.reserve(hlsl.size() + 64);
  for (const char c : hlsl) {
    if (c == '$') t += "od_S_";
    else t += c;
  }
  return "#define and(a, b) ((a) && (b))\n#define or(a, b) ((a) || (b))\n" +
         Preparer(SansConstLocaux(MacrosTextures(BouclesDeroulees(MemExportAPlat(t)))));
}

std::string Preparer(std::string_view hlsl) {
  std::string t = SansLecturesBrutes(hlsl);
  // RENUT_CUBE_SET / RENUT_CUBE_GET : glslang ne sait pas coller un nombre et un nom (« j##u »).
  for (size_t p = 0; (p = t.find("j##u", p)) != std::string::npos;) t.replace(p, 4, "uint(j)");
  t = SansDecalages64(t);
  t = RemplacerMot(t, "dword", "od_dword");
  t = RemplacerMot(t, "texture", "od_texture");
  // ds2-nx (2026-11-18): XenosRecomp writes any() / all() of a single comparison (Dark Souls II: "clip(select(any(c252.y
  // > c254.y), ...))", 171 of 1,484 shaders). HLSL takes a scalar there; glslang makes it an OpAny / OpAll of a bool,
  // which the SPIR-V validator refuses at the legalisation ("Expected operand to be vector bool"). The same results,
  // through overloads that take a scalar too.
  t = RemplacerMot(t, "any", "od_any");
  t = RemplacerMot(t, "all", "od_all");
  return "#define __spirv__ 1\n#define select(c, a, b) ((c) ? (a) : (b))\n"
         "bool od_any(bool v) { return v; }\n"
         "bool od_any(bool2 v) { return v.x || v.y; }\n"
         "bool od_any(bool3 v) { return v.x || v.y || v.z; }\n"
         "bool od_any(bool4 v) { return v.x || v.y || v.z || v.w; }\n"
         "bool od_all(bool v) { return v; }\n"
         "bool od_all(bool2 v) { return v.x && v.y; }\n"
         "bool od_all(bool3 v) { return v.x && v.y && v.z; }\n"
         "bool od_all(bool4 v) { return v.x && v.y && v.z && v.w; }\n" + t;
}

}  // namespace opdarkness::glslang_prep
