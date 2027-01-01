// opdarkness - le recueil des pipelines des parties déjà jouées, intégré au .nro (tools/opdarkness_recueil.py ; idée de ds2-nx).
#pragma once
#include <string>

namespace opdarkness::recueil {
// Une liste de pipelines au format de pipeline_list.bin (render/pipeline.cpp) ; vide si le recueil ne se lit pas.
std::string Liste();
}  // namespace opdarkness::recueil
