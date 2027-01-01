#include "od_recueil.h"

#include <cstddef>

#include <zstd.h>

namespace opdarkness::recueil {
namespace {
#include "od_recueil.inc"
}  // namespace

std::string Liste() {
  std::string s(kRecueilTaille, '\0');
  const size_t n = ZSTD_decompress(s.data(), s.size(), kRecueil, sizeof(kRecueil));
  if (ZSTD_isError(n) || n != s.size()) s.clear();
  return s;
}
}  // namespace opdarkness::recueil
