// opdarkness - la table des shaders du moteur sans aucun shader du jeu : le .nro à distribuer (BANJO_RENUT_RELEASE_SHADERS) ne contient
// aucun shader du jeu (seules 5 empreintes, celles des shaders allégés d'od_retouches.cpp) ; la console fait la sienne depuis les fichiers du joueur (od_shaders_console.h).
// Mêmes symboles que tools/renut_switch_shader_cache.py et tools/renut_release_shaders.py (dont la table garde les fiches des shaders).
#include <cstddef>
#include <cstdint>

#include "renut_engine/gpu/shaders/shader_cache.h"

ShaderCacheEntry g_shaderCacheEntries[1] = {};
extern const size_t g_shaderCacheEntryCount = 0;
ShaderVertexInput g_shaderVertexInputs[1] = {};
ShaderLiteral g_shaderLiterals[1] = {};
extern const uint32_t g_shaderCacheLayout = kShaderCacheLayout;

extern const uint8_t g_compressedDxilCache[] = {0};
extern const size_t g_dxilCacheCompressedSize = 0;
extern const size_t g_dxilCacheDecompressedSize = 0;
extern const uint8_t g_compressedSpirvCache[] = {0};
extern const size_t g_spirvCacheCompressedSize = 0;
extern const size_t g_spirvCacheDecompressedSize = 0;
