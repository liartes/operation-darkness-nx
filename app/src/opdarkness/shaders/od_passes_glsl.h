// opdarkness - passes du GLSL final pour uam, reprises de tools/deko3d_glsl_opt.py (la base ; le script dit ce que fait chacune) pour
// la traduction par la console, sur le texte que rend la conversion (od_deko3d_glsl.h). Chacune rend le même texte que la passe
// Python du même nom : vérifié octet par octet sur les 176 shaders du jeu par tools/od_chaine_verif.py et l'outil PC
// od_chaine_deko3d. Écrites sans std::regex (lent, et récursif : la pile des fils de la console).
// od_passes_glsl.cpp : celles de la 1.0.0 et de ds2-nx ; od_passes_base.cpp : les autres.
#pragma once

#include <string>
#include <vector>

namespace opdarkness::passes_glsl {

enum Etage { kDeux, kVertex, kPixel };
struct Passe {
  const char* nom;
  Etage etage;
  std::string (*fonction)(const std::string&);
  bool vskill = false;  // la seule qui demande l'étage
};

// Toutes, dans l'ordre du script.
const std::vector<Passe>& Passes();
// Celles de l'étage, l'une après l'autre ; rend le nombre de passes qui ont changé le texte.
int Appliquer(std::string& glsl, bool vertex);

std::string VsOut(const std::string& texte);
std::string Pred(const std::string& texte);
std::string Sel(const std::string& texte);
std::string IfMerge(const std::string& texte);
std::string VsZero(const std::string& texte);
std::string PsZero(const std::string& texte);
std::string Bool01(const std::string& texte);
std::string AlphaMask(const std::string& texte);
std::string DoWhile(const std::string& texte);
std::string SelSame(const std::string& texte);
std::string DeadComp(const std::string& texte);
std::string Txq(const std::string& texte);
std::string GuardSel(const std::string& texte);
std::string EarlyKill(const std::string& texte);
std::string FaceSign(const std::string& texte);

std::string ScaleCodes(const std::string& texte);
std::string Alpha(const std::string& texte);
std::string Tess(const std::string& texte);
std::string BoneRow(const std::string& texte);
std::string Sext(const std::string& texte);
std::string SwitchIf(const std::string& texte);
std::string SelArm(const std::string& texte);
std::string EarlyZ(const std::string& texte);
std::string PlainFetch(const std::string& texte);
std::string FetchConv(const std::string& texte);
std::string OneX(const std::string& texte);
std::string ClipSpec(const std::string& texte);
std::string VsEpi(const std::string& texte);
std::string FetchEndian(const std::string& texte);
std::string VFetch(const std::string& texte);
std::string ExpFmt(const std::string& texte);
std::string VsKill(const std::string& texte, bool vertex);
std::string LogClamp(const std::string& texte);
std::string PreShader(const std::string& texte);
std::string FltNeg(const std::string& texte);
std::string Clamp7e3(const std::string& texte);  // avec nan7e3
std::string PwlExact(const std::string& texte);
std::string RawVin(const std::string& texte);
std::string Invariant(const std::string& texte);

}  // namespace opdarkness::passes_glsl
