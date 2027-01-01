#!/usr/bin/env bash
# Collecte PGO, étape 2 : les relevés de la version instrumentée (banjo_pgo_<N>.stream) -> un profil pour GCC (.gcda).
# À lancer là où la version instrumentée a été compilée (incus), dans le même arbre.
#
#   tools/linux/pgo_fusion.sh <dossier des .stream> <dossier du profil> [--all] [--gen-build <.nro instrumenté>]
#
# --all : plusieurs parties de la MÊME version instrumentée. Le dossier du profil doit être neuf (la fusion ajoute à ce qu'elle trouve).
# Le profil est tiré du jeu : le laisser dans out/, jamais versionné. Ensuite, sans relancer le générateur ni post_codegen.py :
#   tools/linux/build_switch.sh --dossier app/out/switch-release -DBANJO_PGO=use -DBANJO_SWITCH_LTO=ON \
#     -DBANJO_RENUT_RELEASE_SHADERS=ON -DBANJO_PGO_DIR_IN_PLACE=<dossier du profil>
#
# Les relevés nomment les fichiers à remplir par le chemin du PC qui a compilé (pgo-inplace/ de l'arbre), et nro_final.py y a remplacé le
# nom du compte : le conteneur monte le dossier du profil à ce chemin-là, tel que le relevé l'écrit.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"
cd "$ROOT"
[ $# -ge 2 ] || { sed -n '2,8p' "$0"; exit 2; }
FLUX="$(realpath "$1")"; mkdir -p "$2"; PROFIL="$(realpath "$2")"; shift 2
case "$FLUX/$PROFIL" in "$HOME/workspace/"*"$HOME/workspace/"*) ;; *) echo "les deux dossiers doivent être sous ~/workspace"; exit 1;; esac
[ -z "$(ls "$PROFIL" | grep '\.gcda$' | head -1)" ] || { echo "$PROFIL contient déjà un profil"; exit 1; }
CIBLE="$("$PY" - "$FLUX" <<'PYEOF'
import glob, os, re, sys
vus = set()
for p in sorted(glob.glob(os.path.join(sys.argv[1], 'banjo_pgo_*.stream'))):
    vus |= set(re.findall(rb'(/[!-\"$-~]*?/pgo(?:-inplace)?)/', open(p, 'rb').read()))
if len(vus) != 1:
    sys.exit('chemins du profil dans les relevés : %s (un seul attendu)' % sorted(vus))
print(os.fsdecode(vus.pop()))
PYEOF
)"
echo "chemin écrit dans le relevé : .../$(basename "$CIBLE")"
docker run --rm -u "$(id -u):$(id -g)" -e HOME="$HOME" -e DEVKITPRO=/opt/devkitpro -e PYTHONPATH="$OD_TOOLS/python-conteneur" \
  -v "$HOME/workspace:$HOME/workspace" -v "$PROFIL:$CIBLE" -w "$ROOT" "$OD_DOCKER_IMAGE" \
  python3 tools/pgo_merge.py "$FLUX" "$CIBLE" "$@"
ls "$PROFIL" | grep -c '\.gcda$'
