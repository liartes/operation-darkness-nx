#!/usr/bin/env bash
# Version PC (Linux, clang-20, Vulkan) : app/out/pc/renut. Équivalent de tools/build_pc.bat ; elle ne sert qu'aux essais.
#
#   JOBS=12 tools/linux/build_pc.sh [--reconfigurer] [--configurer-seulement] [options cmake -D...]
#
# Le code est généré d'abord s'il manque ; ensuite la compilation relance le générateur quand une entrée change.
#   BUILD_DIR (environnement) : un autre dossier que app/out/pc
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"
cd "$ROOT"
RECONF=""; SEUL=""
while [ $# -gt 0 ]; do
  case "$1" in
    --reconfigurer) RECONF=1; shift;;
    --configurer-seulement) SEUL=1; RECONF=1; shift;;
    *) break;;
  esac
done
BUILD_DIR="${BUILD_DIR:-$ROOT/app/out/pc}"
od_lien_jeu
[ -f app/generated/rexglue.cmake ] || tools/linux/codegen.sh
if [ -n "$RECONF" ] || [ ! -f "$BUILD_DIR/CMakeCache.txt" ]; then
  cmake -S app -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$OD_CC" -DCMAKE_CXX_COMPILER="$OD_CXX" \
    -DCMAKE_C_FLAGS=-march=x86-64-v2 -DCMAKE_CXX_FLAGS=-march=x86-64-v2 \
    -DREXGLUE_ENABLE_TRACY=OFF -DREXGLUE_USE_D3D12=OFF -DREXGLUE_USE_VULKAN=ON -DREXSDK_DIR="$ROOT/sdk" \
    -DBANJO_RENUT_RENDERER=ON -DPython3_EXECUTABLE="$PY" \
    -DBANJO_GLSLANG_VALIDATOR="$ROOT/out/glslang/StandAlone/glslangValidator" "$@"
fi
[ -n "$SEUL" ] && exit 0
cmake --build "$BUILD_DIR" -j "$JOBS"
ls -la "$BUILD_DIR/renut"
