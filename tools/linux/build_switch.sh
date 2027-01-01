#!/usr/bin/env bash
# Version Switch (devkitA64 dans le conteneur devkitPro) : <dossier>/renut.nro (compressé, pour la console) et
# <dossier>/renut_unpacked.nro (le même non compressé, pour l'émulateur). Équivalent de tools/build_switch.bat,
# build_switch_guard.bat et build_switch_release.bat de la base.
#
#   tools/linux/build_switch.sh [--reconfigurer] [--configurer-seulement] [--dossier app/out/switch] [options cmake -D...]
#
# Un dossier par sorte de compilation (changer les options d'un dossier recompile tout le jeu) :
#   app/out/switch          tous les jours : shaders du jeu dans le .nro, ni LTO ni PGO
#   app/out/switch-pgo-gen  -DBANJO_PGO=generate -DBANJO_SWITCH_LTO=ON
#   app/out/switch-release  -DBANJO_PGO=use -DBANJO_SWITCH_LTO=ON -DBANJO_RENUT_RELEASE_SHADERS=ON
# Le code généré vient du PC (tools/linux/codegen.sh) : le conteneur ne peut pas lancer rexglue.
# Formes de calcul allégées (BLUR_NX_ONLY) : les trois que les recensements sur PC ont trouvées sans aucun cas dans ce jeu
# (docs/opdarkness-near-exact.md) ; éteindre : -DBLUR_NEAR_EXACT=OFF.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"
cd "$ROOT"
RECONF=""; SEUL=""; BUILD=app/out/switch
while [ $# -gt 0 ]; do
  case "$1" in
    --reconfigurer) RECONF=1; shift;;
    --configurer-seulement) SEUL=1; RECONF=1; shift;;
    --dossier) BUILD="$2"; shift 2;;
    *) break;;
  esac
done
case "$BUILD" in /*) ;; *) BUILD="$ROOT/$BUILD";; esac
[ -f app/generated/rexglue.cmake ] || { echo "pas de app/generated : lancer tools/linux/codegen.sh"; exit 1; }
O="$ROOT/out/deko3d_tools_conteneur"
[ -x "$O/uam-build/uam" ] || { echo "pas d'outils du conteneur : lancer tools/linux/setup_tools.sh"; exit 1; }
# Icône : la jaquette fournie par l'utilisateur (nro-icon.png du dépôt principal, jamais versionnée) ; sinon celle de libnx.
ICONE="${OD_ICONE:-$HOME/workspace/operation-darkness-nx/nro-icon.png}"
if [ -f "$ICONE" ] && [ ! out/switch-icone.jpg -nt "$ICONE" ]; then
  "$PY" tools/switch/icone.py "$ICONE" out/switch-icone.jpg || echo "icône non faite (PIL absent ?) : celle de libnx"
fi
CONF="true"
if [ -n "$RECONF" ] || [ ! -f "$BUILD/CMakeCache.txt" ] || [ $# -gt 0 ]; then
  CONF="cmake -S '$ROOT/app' -B '$BUILD' -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE='$ROOT/tools/switch/cmake/switch-devkitA64.cmake' -DDEVKITPRO=/opt/devkitpro \
    -DREXSDK_DIR='$ROOT/sdk' -DREXGLUE_SWITCH_NVK_SDK='$NVK_SDK' \
    -DBLUR_NEAR_EXACT=ON '-DBLUR_NX_ONLY=REX_NX_DIV_NO_CHECK;REX_NX_FCMP_NO_UN;REX_NX_XER_SO_ZERO' \
    -DBANJO_GLSLANG_VALIDATOR='$ROOT/out/glslang_conteneur/StandAlone/glslangValidator' \
    -DBANJO_DEKO3D_SPIRV_CROSS='$O/spirv-cross-build/spirv-cross' -DBANJO_DEKO3D_UAM='$O/uam-build/uam'"
  for a in "$@"; do CONF="$CONF $(printf %q "$a")"; done
fi
mkdir -p "$BUILD"
if [ -n "$SEUL" ]; then od_conteneur "set -e; $CONF"; exit 0; fi
od_conteneur "set -e; $CONF; cmake --build '$BUILD' -j $JOBS"
# Dossier personnel retiré, puis programme compressé (port 2257) : renut.nro pour la console, renut_unpacked.nro pour l'émulateur.
"$PY" tools/linux/nro_final.py "$BUILD"
ls -la "$BUILD"/*.nro
