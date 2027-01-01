#!/usr/bin/env bash
# Traduit le jeu (app/assets/default.xex) en C++ : équivalent de tools/codegen.ps1, puis tools/post_codegen.py en entier.
#
#   tools/linux/codegen.sh [--sans-post]
#
# Entrées : app/renut_manifest.toml et ce qu'il inclut. Sorties : app/generated, out/codegen.log, out/renut_image.bin
# (l'image du jeu en mémoire, lue par les étapes suivantes). Rien de tout cela n'est versionné.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"
cd "$ROOT"
[ -x "$REXGLUE" ] || { echo "pas de $REXGLUE : lancer tools/linux/setup_tools.sh"; exit 1; }
od_lien_jeu
mkdir -p out
code=0
# Toujours depuis un dossier vide : le générateur laisse les fichiers qu'il croit inchangés, et post_codegen.py remettait alors
# un en-tête plus ancien que le générateur (2026-12-30). Rien d'écrit à la main dans ce dossier.
rm -rf app/generated
mkdir -p app/generated
(cd app && REXGLUE_DUMP_IMAGE="$ROOT/out/renut_image.bin" "$REXGLUE" codegen --ignore-stamp renut_manifest.toml \
  > "$ROOT/out/codegen.log" 2>&1) || code=$?
tail -4 out/codegen.log
[ $code -eq 0 ] || { echo "échec du générateur (code $code) : out/codegen.log"; exit $code; }
[ "${1:-}" = "--sans-post" ] || REXSDK_DIR="$ROOT/sdk" "$PY" tools/post_codegen.py
