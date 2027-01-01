#!/usr/bin/env bash
# Dépôt public : l'arbre du dernier commit de cette branche, sans ce qui ne doit pas être publié, posé dans le dépôt public local.
# Rien n'est committé là-bas ni poussé : relire `git -C <dépôt> status`, puis un commit en anglais.
#
#   tools/linux/depot_public.sh [dépôt public]        (~/workspace/operation-darkness-nx-public)
#
# Laissés de côté : pgo-inplace/ (profil de Beautiful Katamari, celui de la base), natives/ (fonctions d'autres jeux, gardées par la base pour
# référence, jamais compilées), app/icon/ (jaquette de Katamari, version Windows), app/.github/ (formulaires de la base), dist/ (archive et annonce).
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
PUB="$(realpath "${1:-$HOME/workspace/operation-darkness-nx-public}")"; SANS=(pgo-inplace natives app/icon app/.github dist)
[ -z "$(git status --porcelain)" ] || { echo "modifications non committées ici : committer d'abord"; exit 1; }
[ -z "$(git -C "$PUB" status --porcelain)" ] || { echo "$PUB a des modifications : les regarder d'abord"; exit 1; }
git -C "$PUB" fetch -q origin
git -C "$PUB" merge-base --is-ancestor origin/main HEAD || { echo "GitHub a des commits absents de $PUB (ajoutés depuis le site ?) : les reprendre d'abord"; exit 1; }
git -C "$PUB" fetch -q "$PWD" HEAD
git -C "$PUB" read-tree -u --reset FETCH_HEAD
# .github/ n'existe que dans le dépôt public (FUNDING.yml, ajouté par l'utilisateur sur le site) : gardé.
git -C "$PUB" cat-file -e HEAD:.github 2>/dev/null && git -C "$PUB" checkout -q HEAD -- .github
git -C "$PUB" rm -rqf --ignore-unmatch -- "${SANS[@]}"
# Contrôles : rien de personnel, aucun fichier du jeu.
U="$(id -un)"
! git -C "$PUB" grep --cached -lE "$U@|/home/$U" || { echo "nom du compte dans les fichiers ci-dessus"; exit 1; }
! git -C "$PUB" grep --cached -lE '192\.168\.1\.[0-9]' -- ':!*/thirdparty/*' || { echo "adresse du réseau local dans les fichiers ci-dessus"; exit 1; }
! git -C "$PUB" ls-files | grep -iE '\.(nro|nso|elf|xex|iso|igb|xwb|xzp|wmv|ptc|cel|gcda|stream|dksh|mesp)$' || { echo "fichier à ne pas publier"; exit 1; }
git -C "$PUB" config diff.renameLimit 30000
echo "$(git -C "$PUB" ls-files | wc -l) fichiers ; $(git -C "$PUB" diff --cached --shortstat)"
