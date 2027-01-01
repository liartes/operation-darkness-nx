#!/usr/bin/env bash
# Outils du PC, à construire une fois par machine (équivalent de tools/build_host.bat, build_glslang.bat et
# deko3d_build_tools.sh de la base) :
#
#   sdk/out/linux-amd64/rexglue          le générateur de code (dossier de compilation : out/host)
#   app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/{bin,lib}/x64   liens vers DXC pour Linux (gpu.cmake)
#   out/glslang, out/deko3d_tools        glslangValidator ; SPIRV-Cross et uam, pour le PC
#   out/glslang_conteneur, out/deko3d_tools_conteneur   les mêmes construits dans le conteneur devkitPro, dont la glibc
#                                        est plus ancienne : la compilation Switch les lance
#
#   tools/linux/setup_tools.sh [--sans-conteneur]
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"
cd "$ROOT"
mkdir -p out
# Trois constructions en même temps : les processus sont partagés entre elles.
MOITIE=$(( JOBS > 3 ? JOBS / 2 : 1 )); QUART=$(( JOBS > 3 ? JOBS / 4 : 1 ))
[ -x "$DXC_DIR/bin/dxc" ] || { echo "pas de DXC dans $DXC_DIR (version Linux de Microsoft, 1.8.2505)"; exit 1; }
[ -d "$SPIRV_CROSS_SRC" ] || { echo "pas de SPIRV-Cross dans $SPIRV_CROSS_SRC (vulkan-sdk-1.4.304.0)"; exit 1; }

echo "== rexglue"
[ -f out/host/CMakeCache.txt ] || cmake -S sdk -B out/host -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$OD_CC" -DCMAKE_CXX_COMPILER="$OD_CXX" -DREXGLUE_ENABLE_TRACY=OFF \
  -DCMAKE_C_FLAGS=-march=x86-64-v2 -DCMAKE_CXX_FLAGS=-march=x86-64-v2 > out/host_configure.log
# En parallèle du reste ; -k 0 : toutes les erreurs d'un coup.
(ninja -C out/host -k 0 -j "$MOITIE" rexglue > out/host_build.log 2>&1) & P_REXGLUE=$!

echo "== liens DXC"
D=app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin
mkdir -p "$D/bin/x64" "$D/lib/x64"
ln -sfn "$DXC_DIR/bin/dxc" "$D/bin/x64/dxc-linux"
for l in libdxcompiler.so libdxil.so; do ln -sfn "$DXC_DIR/lib/$l" "$D/lib/x64/$l"; done

# $1 dossier de SPIRV-Cross et uam, $2 dossier de glslang, $3 compilateur C, $4 compilateur C++
construire() {
  local out="$1" gl="$2" cc="$3" cxx="$4"
  mkdir -p "$out/spirv-cross-build" "$out/uam-build" "$gl"
  cmake -S "$SPIRV_CROSS_SRC" -B "$out/spirv-cross-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx" -DSPIRV_CROSS_ENABLE_TESTS=OFF \
    -DSPIRV_CROSS_SHARED=OFF -DSPIRV_CROSS_ENABLE_C_API=OFF > "$out/spirv-cross-build/configure.log"
  ninja -C "$out/spirv-cross-build" -j "$JOBS" spirv-cross > "$out/spirv-cross-build/build.log"
  cmake -S app/thirdparty/uam -B "$out/uam-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx" > "$out/uam-build/configure.log"
  ninja -C "$out/uam-build" -j "$JOBS" uam_tool > "$out/uam-build/build.log"
  cmake -S sdk/thirdparty/glslang -B "$gl" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx" -DENABLE_OPT=OFF -DGLSLANG_TESTS=OFF \
    -DENABLE_GLSLANG_BINARIES=ON -DENABLE_HLSL=OFF -DGLSLANG_ENABLE_INSTALL=OFF > "$gl/configure.log"
  ninja -C "$gl" -j "$JOBS" glslangValidator > "$gl/build.log"
  # Des outils Python de la base cherchent les noms de Windows (.exe) : des liens.
  ln -sfn spirv-cross "$out/spirv-cross-build/spirv-cross.exe"
  ln -sfn uam "$out/uam-build/uam.exe"
  "$out/uam-build/uam" --version
}

echo "== SPIRV-Cross, uam, glslangValidator pour le PC (out/outils_pc.log)"
(JOBS=$QUART; construire "$ROOT/out/deko3d_tools" "$ROOT/out/glslang" "$OD_CC" "$OD_CXX" > out/outils_pc.log 2>&1) & P_PC=$!
P_CONT=""

if [ "${1:-}" != "--sans-conteneur" ]; then
  echo "== les mêmes dans le conteneur devkitPro (out/outils_conteneur.log)"
  od_conteneur "set -e; JOBS=$QUART; SPIRV_CROSS_SRC='$SPIRV_CROSS_SRC'; ROOT='$ROOT'; $(declare -f construire); \
    construire '$ROOT/out/deko3d_tools_conteneur' '$ROOT/out/glslang_conteneur' gcc g++; \
    env LD_LIBRARY_PATH='$D/lib/x64' '$D/bin/x64/dxc-linux' --version" > out/outils_conteneur.log 2>&1 & P_CONT=$!
fi
ECHEC=0
wait $P_PC || { echo "échec : outils du PC"; tail -15 out/outils_pc.log; ECHEC=1; }
[ -z "$P_CONT" ] || wait $P_CONT || { echo "échec : outils du conteneur"; tail -15 out/outils_conteneur.log; ECHEC=1; }
wait $P_REXGLUE || { echo "échec : rexglue"; grep -E "error:|FAILED|undefined" out/host_build.log | cut -c1-240 | sort | uniq -c | head -40; ECHEC=1; }
[ $ECHEC = 0 ] || exit 1
echo "outils prêts"
