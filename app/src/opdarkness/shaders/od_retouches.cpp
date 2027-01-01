// opdarkness - les allègements de shaders propres au jeu (od_retouches.h), d'après tools/opdarkness_shader_edits.py.

#include "od_retouches.h"

#include <algorithm>
#include <string_view>

#include <fmt/format.h>

#include "od_motif.h"

namespace opdarkness::retouches {
namespace {

using sv = std::string_view;
constexpr size_t npos = std::string::npos;
constexpr sv kMarque = "// opdarkness_shader_edits.py";
constexpr sv kFlou = "ps_08fb9abd43fe7c0c";
constexpr sv kMoyenne = "ps_e3871126342211f6";
constexpr sv kOmbresPs[] = {"ps_4c5cfd54864d90bf", "ps_ec78065cf82cfb45"};
constexpr sv kOmbresVs[] = {"vs_a75dae485a8c8b7b", "vs_e45c1440418e62b8"};

bool Parmi(const std::string& nom, const sv (&liste)[2]) { return nom == liste[0] || nom == liste[1]; }

size_t Compter(const std::string& s, sv motif) {
  size_t n = 0;
  for (size_t p = s.find(motif); p != npos; p = s.find(motif, p + motif.size())) ++n;
  return n;
}
void Remplacer(std::string& s, sv de, const std::string& par) {  // la première fois
  if (const size_t p = s.find(de); p != npos) s.replace(p, de.size(), par);
}

std::string Lecture(int s, sv coord, sv champs) {
  return fmt::format("tfetch2D(nSampler{0}_Texture2DDescriptorIndex, nSampler{0}_SamplerDescriptorIndex, {1}, float2(0, 0)).{2}", s, coord,
                     champs);
}

bool Flou(std::string& t, int mode) {
  static constexpr sv kDebut = "\tr6.y = tfetch2D(nSampler3_Texture2DDescriptorIndex", kFin = "\toC0.w = 1.0;";
  const size_t debut = t.find(kDebut), fin = t.find(kFin);
  if (Compter(t, kDebut) != 1 || Compter(t, kFin) != 1 || fin < debut) return false;
  if (mode == 2) {
    t.insert(fin, fmt::format("\t[branch] if (iPos.x >= 640.0) {{ {}\n\t\tfloat zc = {};\n\t\tfloat3 bc = {};\n\t\tfloat3 sc = {};\n"
                              "\t\toC0.xyz = (bc * c252.yyy + -sc) * abs(zc * 2.0 + -1.0) + sc;\n\t}}\n"
                              "\tif (abs(iPos.x - 640.0) < 1.0) oC0.xyz = float3(1.0, 0.85, 0.0);\n",
                              kMarque, Lecture(3, "iTexCoord0.xy", "x"), Lecture(2, "iTexCoord0.xy", "xyz"),
                              Lecture(1, "iTexCoord0.xy", "xyz")));
  } else {
    t.replace(debut, fin - debut,
              fmt::format("\t{} : le point central seul\n\tr6.y = {};\n\tr4.xyz = {};\n\tr8.xyz = {};\n"
                          "\toC0.xyz = (r4.xyz * c252.yyy + -r8.xyz) * abs(r6.y * 2.0 + -1.0) + r8.xyz;\n",
                          kMarque, Lecture(3, "r0.xy", "x"), Lecture(2, "r0.xy", "xyz"), Lecture(1, "r0.xy", "xyz")));
  }
  return true;
}

bool Ombres(std::string& t) {
  static constexpr sv kDebut = "\tCubeMapData cubeMapData = (CubeMapData)0;\n";
  if (Compter(t, kDebut) != 1 || t.find("iTexCoord2 : TEXCOORD2") == npos) return false;
  t.insert(t.find(kDebut) + kDebut.size(),
           fmt::format("\t{} : hors de la zone de la carte d'ombres, rien à assombrir\n\t{{\n"
                       "\t\t// x ou y hors de [-0,03 z, 1,03 z], ou z <= 0 : un seul test (|x - z/2| ou |y - z/2| >= 0,53 z).\n"
                       "\t\tconst float3 t = iTexCoord2.xyz;\n"
                       "\t\tif (max(abs(t.x - 0.5 * t.z), abs(t.y - 0.5 * t.z)) >= 0.53 * t.z)\n\t\t\tdiscard;\n\t}}\n",
                       kMarque));
  return true;
}

// La moyenne de 4 x 4 points : le jeu les lit un par un, aux décalages -1,5 -0,5 0,5 1,5. Entre quatre points voisins, une lecture au
// filtre linéaire rend leur moyenne ; les décalages 0 5, 2 7, 8 13, 10 15 sont les diagonales des quatre carrés.
bool Moyenne(std::string& t) {
  static constexpr sv kDebut = "\tr14.xy = r0.xy + g_avSampleOffsets(0).xy;\n", kFin = "\toC0.xyzw = renutXMul(r0.xyzw, c255.xxxx);";
  const size_t debut = t.find(kDebut), fin = t.find(kFin);
  if (Compter(t, kDebut) != 1 || Compter(t, kFin) != 1 || fin < debut) return false;
  const auto carre = [](int a, int b) {
    return Lecture(1, fmt::format("r0.xy + 0.5 * (g_avSampleOffsets({}).xy + g_avSampleOffsets({}).xy)", a, b), "xyzw");
  };
  t.replace(debut, fin - debut, fmt::format("\t{} : quatre lectures filtrées pour seize\n\tr0.xyzw = 4.0 * ({}\n\t\t+ {}\n\t\t+ {}\n\t\t+ {});\n",
                                            kMarque, carre(0, 5), carre(2, 7), carre(8, 13), carre(10, 15)));
  return true;
}

// Le filtre du moteur (kLinearClampSamplerSlot, 0 : celui d'une texture liée sans le mot de son filtre) à la place de celui du jeu.
bool Filtre(std::string& t) {
  static constexpr sv kLiaison = " texb=0:0:384\n";
  if (Compter(t, kLiaison) != 1) return false;
  Remplacer(t, kLiaison, " texb=0:0:65535\n");
  return true;
}

bool Sortie(std::string& t) {
  const size_t main = t.find("void main()"), i = t.find("0.52999", main == npos ? 0 : main), j = i == npos ? npos : t.find("discard;", i);
  if (j == npos || Compter(t, "0.52999") != 1 || std::count(t.begin() + long(i), t.begin() + long(j), '{') != 1) return false;
  t.replace(j, 8, fmt::format("discard;\n        return; {}", kMarque));
  Remplacer(t, "\nvoid main()", "\n#define DK_CULL_PLANES 5\nvoid main()");
  return true;
}

bool Plans(std::string& t) {
  static const motif::Motif kSortieT2(R"(out_var_TEXCOORD2 = vec4\((_\d+)\.x, \1\.y, \1\.z, [^;]*\);)");
  static constexpr sv kDistance = "out float gl_ClipDistance[1];";
  const auto sorties = kSortieT2.Toutes(t);
  const size_t fin = t.find_last_not_of(" \t\n\r");
  if (sorties.size() != 1 || Compter(t, kDistance) != 1 || fin == npos || t[fin] != '}') return false;
  const std::string t2 = sorties[0].S(1);
  t.resize(fin);
  Remplacer(t, kDistance, "out float gl_ClipDistance[6];\n#define DK_CULL_PLANES 5");
  t += fmt::format("    {0} : triangles entièrement hors de la zone de la carte d'ombres\n"
                   "    gl_ClipDistance[1u] = {1}.x + 0.03 * {1}.z;\n    gl_ClipDistance[2u] = 1.03 * {1}.z - {1}.x;\n"
                   "    gl_ClipDistance[3u] = {1}.y + 0.03 * {1}.z;\n    gl_ClipDistance[4u] = 1.03 * {1}.z - {1}.y;\n"
                   "    gl_ClipDistance[5u] = {1}.z;\n}}\n",
                   kMarque, t2);
  return true;
}

Bilan De(bool faite) { return faite ? kFaite : kFormeInattendue; }

}  // namespace

Reglages& Courants() {
  static Reglages r;
  return r;
}

Bilan Hlsl(const std::string& nom, std::string& hlsl, const Reglages& reglages) {
  if (nom == kMoyenne && reglages.moyenne) return De(Moyenne(hlsl));
  if (nom == kFlou && reglages.flou) return De(Flou(hlsl, reglages.flou));
  if (reglages.ombres && Parmi(nom, kOmbresPs)) return De(Ombres(hlsl));
  return kRien;
}

Bilan Glsl(const std::string& nom, std::string& glsl, const Reglages& reglages) {
  if (nom == kMoyenne && reglages.moyenne) return De(Filtre(glsl));
  if (reglages.ombres && Parmi(nom, kOmbresPs)) return De(Sortie(glsl));
  if (reglages.ombres && Parmi(nom, kOmbresVs)) return De(Plans(glsl));
  return kRien;
}

}  // namespace opdarkness::retouches
