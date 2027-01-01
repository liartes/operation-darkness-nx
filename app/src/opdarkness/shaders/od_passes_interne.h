// opdarkness - ce que od_passes_base.cpp prend à od_passes_glsl.cpp : les fonctions communes de tools/deko3d_glsl_opt.py en C++.
#pragma once

#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace opdarkness::passes_glsl::interne {

struct Select {  // _gs_selects : une condition, ses deux bras et l'appel entier
  std::string cond;
  size_t vrai_a, vrai_b, faux_a, faux_b, appel_a, appel_b;
};

bool CorpsMain(const std::string& t, size_t& a, size_t& b);                     // main_span
std::string AvantMain(const std::string& t, const std::string& code);            // insert_before_main
std::string InsertGlobals(const std::string& t, const std::string& code);        // insert_globals
size_t Fermante(const std::string& t, size_t debut, char ouvre, char ferme);     // matching (npos : aucune)
bool Statements(const std::string& t, std::vector<std::pair<size_t, size_t>>& s);  // _statements
int BreaksOutsideLoops(const std::string& t);                                    // _breaks_outside_loops
std::vector<Select> Selects(const std::string& e, const std::unordered_set<std::string>& booleens);
std::string Unparen(const std::string& e);                                       // _unparen
std::vector<std::string> Lignes(const std::string& t);                           // split('\n')
std::string Joindre(const std::vector<std::string>& l);

}  // namespace opdarkness::passes_glsl::interne
