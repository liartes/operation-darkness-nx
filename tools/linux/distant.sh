#!/usr/bin/env bash
# Les grosses compilations et les essais sur la machine distante (ssh « incus » depuis le 2026-12-30, « ryzen » avant), cet arbre-ci étant la source :
#
#   tools/linux/distant.sh pousser              envoie l'arbre au même chemin là-bas. Jamais envoyés ni effacés : out/,
#                                             app/out/, sdk/out/, app/generated/ (chaque machine a les siens), app/assets
#   tools/linux/distant.sh lancer <commande...> envoie puis lance la commande dans l'arbre là-bas
#   tools/linux/distant.sh prendre <chemin...>  rapporte des chemins de l'arbre (par ex. app/out/switch/renut.nro)
#
# OD_DISTANT : autre machine ssh. Les profils PGO (pgo/, pgo-inplace/) partent avec l'arbre.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"
HOTE="${OD_DISTANT:-incus}"
REL="${ROOT#"$HOME"/}"

pousser() {
  ssh "$HOTE" "mkdir -p ~/$REL"
  rsync -a --delete --info=stats0 \
    --exclude '/out/' --exclude '/app/out/' --exclude '/sdk/out/' --exclude '/app/generated/' --exclude '/app/assets' \
    --exclude '__pycache__/' --exclude '/app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/bin/' \
    --exclude '/app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/lib/' \
    --exclude '/.git' "$ROOT/" "$HOTE:$REL/"
}

case "${1:-}" in
  pousser) pousser;;
  lancer) shift; pousser; ssh "$HOTE" "cd ~/$REL && $*";;
  prendre) shift; for p in "$@"; do mkdir -p "$ROOT/$(dirname "$p")"; rsync -a "$HOTE:$REL/$p" "$ROOT/$(dirname "$p")/"; done;;
  *) sed -n '2,10p' "$0"; exit 2;;
esac
