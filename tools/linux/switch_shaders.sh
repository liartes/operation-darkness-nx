#!/usr/bin/env bash
# Shaders du jeu pour la version Switch, faits sur le PC (équivalent de tools/switch_shaders.ps1 de la base) : le paquet GLSL
# app/out/renut_switch/deko3d_glsl*.{bin,cpp} et le cache shader_cache_switch.cpp que tools/linux/build_switch.sh compile.
# Essais seulement : dans la version à publier, la console traduit elle-même (étape 6 du rebase). Données dérivées du jeu :
# out/ et app/out/ ne sont jamais versionnés.
#
#   tools/linux/switch_shaders.sh [--sans-uam]      (après tools/linux/build_pc.sh, qui construit XenosRecomp et relève les shaders)
#   PC_BUILD=<dossier> : la compilation PC à utiliser (app/out/pc) ; OPDARKNESS_FLOU, OPDARKNESS_OMBRES : comme gpu.cmake.
#
# Écarts avec le script de la base : tools/opdarkness_shader_edits.py après l'early alpha ; pas de pgr3_no_fallthrough.py.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"
cd "$ROOT"
UAM=""; [ "${1:-}" = "--sans-uam" ] && UAM="--no-uam"
PC_BUILD="${PC_BUILD:-$ROOT/app/out/pc}"
EXE="$PC_BUILD/xenos_recomp/build/XenosRecomp/XenosRecomp"
COMMUN="$ROOT/app/thirdparty/reblue-XenosRecomp/XenosRecomp/shader_common.h"
RELEVE="$ROOT/out/renut_shader_dump"
W="$ROOT/out/deko3d_shaders"
[ -x "$EXE" ] || { echo "pas de $EXE : lancer tools/linux/build_pc.sh"; exit 1; }
[ -d "$RELEVE" ] || { echo "pas de $RELEVE : lancer tools/linux/build_pc.sh"; exit 1; }
unset BANJO_CENTROID BANJO_HLSL_OVERRIDE BANJO_DEKO3D_SPIRV_DIR BANJO_HLSL_DUMP_ONLY
rm -rf "$W/early_alpha_hlsl" "$W/spirv" "$W/glsl" "$W/glsl_opt"
mkdir -p "$W/early_alpha_hlsl" "$W/spirv"
BANJO_HLSL_DUMP_ONLY=1 "$EXE" "$RELEVE" "$W/early_alpha_pass1.cpp" "$COMMUN" "$W/early_alpha_hlsl"
"$PY" tools/renut_early_alpha.py "$W/early_alpha_hlsl"
"$PY" tools/opdarkness_shader_edits.py "$W/early_alpha_hlsl" --flou "${OPDARKNESS_FLOU:-1}" --ombres "${OPDARKNESS_OMBRES:-1}" --moyenne "${OPDARKNESS_MOYENNE:-1}"
BANJO_HLSL_OVERRIDE="$W/early_alpha_hlsl" BANJO_DEKO3D_SPIRV_DIR="$W/spirv" "$EXE" "$RELEVE" "$W/shader_cache_deko3d.cpp" "$COMMUN"
"$PY" tools/deko3d_shaders.py --spirv "$W/spirv" --out "$W" $UAM
"$PY" tools/deko3d_glsl_opt.py --in "$W/glsl" --out "$W/glsl_opt"
"$PY" tools/opdarkness_shader_edits.py "$W/glsl_opt" --glsl --ombres "${OPDARKNESS_OMBRES:-1}" --moyenne "${OPDARKNESS_MOYENNE:-1}"
"$PY" tools/deko3d_shader_package.py --glsl "$W/glsl_opt" --out app/out/renut_switch
"$PY" tools/renut_switch_shader_cache.py --pc "$PC_BUILD"
ls -la app/out/renut_switch
