#!/usr/bin/env bash
# Un essai de la version PC, avec captures d'écran, sur l'écran virtuel (ssh) ou l'écran de la session. Équivalent de
# tools/run_pc.ps1. N'arrête que le jeu qu'il a lancé.
#
#   MANETTE="$(tools/linux/scenario_combat.sh)" tools/linux/run_pc.sh <nom> <secondes> [options du jeu...]
#
# Comme sur la Switch : la courbe de luminosité du jeu (banjo_renut_game_gamma). renut_vsync=false : sur l'écran virtuel, une
# présentation synchronisée n'arrive qu'une fois par seconde.
#
# BUILD_DIR et BIBLIO : le programme et la bibliothèque d'une autre version (comparaisons).
# Résultats dans out/pc_runs/<nom> (données du jeu : jamais versionnées) : <nom>.log, sortie.txt, *.png toutes les PAS s
# (environnement, 15 par défaut). Profil et sauvegarde : out/pc_user (UTILISATEUR=dossier : un autre).
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"
NOM="$1"; DUREE="$2"; shift 2
DOSSIER="$ROOT/out/pc_runs/$NOM"
BIN="${BUILD_DIR:-$ROOT/app/out/pc}"
rm -rf "$DOSSIER"; mkdir -p "$DOSSIER"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
[ -n "${DISPLAY:-}" ] || export DISPLAY="$("$ROOT/tools/linux/ecran.sh")"
cd "$BIN"
touch "$DOSSIER/.debut"
code=0
LD_LIBRARY_PATH="${BIBLIO:-$ROOT/sdk/out/linux-amd64}:${LD_LIBRARY_PATH:-}" timeout -k 5 "$DUREE" ./renut \
  --log_file="$DOSSIER/$NOM.log" --log_file_writer=false --audio_mute=true --fullscreen=false \
  --game_data_root="$OD_JEU" --user_data_root="${UTILISATEUR:-$ROOT/out/pc_user}" --license_mask=1 \
  --renut_vsync=false --banjo_renut_game_gamma=true --nfsmw_captura_cada_s="${PAS:-15}" --nfsmw_captura_max=80 ${MANETTE:+--input_script="$MANETTE"} "$@" \
  > "$DOSSIER/sortie.txt" 2>&1 || code=$?
# Un jeu arrêté de force laisse sa mémoire partagée (/dev/shm plein : « Erreur du bus » au lancement suivant) : celle de cet essai,
# si aucun autre programme ne la tient.
for m in $(find /dev/shm -maxdepth 1 -name 'xenia_memory_*' -user "$(id -un)" -newer "$DOSSIER/.debut"); do
  fuser -s "$m" 2>/dev/null || rm -f "$m"
done
find "$BIN" -maxdepth 2 -name '*.png' -newer "$DOSSIER/.debut" -exec mv -t "$DOSSIER" {} +
rm -f "$DOSSIER/.debut"
echo "code $code (124 : arrêté au bout de $DUREE s) ; $(ls "$DOSSIER" | grep -c png) captures ; DISPLAY=$DISPLAY"
tail -4 "$DOSSIER/sortie.txt"; grep -a -E "FATAL|\[critical\]|\[error\]" "$DOSSIER/$NOM.log" | head -20
