#!/usr/bin/env bash
# Essai du .nro dans Ryujinx sur la machine de compilation (sans écran : tools/linux/ecran.sh). À lancer là-bas, dans
# l'arbre, ou d'ici : tools/linux/distant.sh lancer tools/linux/ryujinx.sh ...  D'après ds2-nx et tools/distant de main.
#
#   tools/linux/ryujinx.sh <nom> <durée s> ['clé = valeur' ...]
#
# Ryujinx tourne sur son propre dossier de données (~/ryujinx-instances/odult, copié une fois de ~/.config/Ryujinx sans les
# cartes des autres jeux : clés, micrologiciel, réglages) : rien n'est touché ailleurs. Sa carte émulée reçoit
#   sdmc:/switch/operation-darkness-nx/operation-darkness-nx.nro   NRO=..., par défaut app/out/switch/renut_unpacked.nro
#          (l'émulateur refuse le .nro compressé du port 2257)
#   .../opdarkness.toml    app/opdarkness_switch.toml (ou BASE=<toml>), chaque ligne donnée remplaçant sa clé
#   .../game_root          lien vers les fichiers du jeu (OD_JEU)
# Sauvegardes et shaders installés restent d'un essai au suivant. Résultats dans out/ryujinx/<nom>/ : toml, journaux,
# captures.
#   FENETRE="<début s> <fin s> <pas s>"  captures de la fenêtre (xwd -> PNG)
#   MANETTE="<script>"                   manette de script (clé input_script de la base : "30:START,35:A,40:LSUP@2.5"), par ex.
#                                        "$(tools/linux/scenario_combat.sh 60)" ; CLE_MANETTE=od_manette pour la 1.0.0
#   INSTANCE=<nom>                       autre dossier de données, pour des essais en parallèle (3 au plus)
#   NRO_NOM=<nom>.nro                    son nom sur la carte. L'émulateur ne donne pas au .nro son propre chemin : le jeu prend
#                                        celui de REX_SWITCH_FALLBACK_EXE (operation-darkness-nx.nro ici ; la branche renut
#                                        et la 1.0.0 : operation-darkness-nx-renut.nro). Un autre nom : arrêt au démarrage.
#   SANS_GUI=1                           la fenêtre du jeu seule
#   JUSQUA=<chemin>                      fin dès que ce fichier du dossier du jeu existe (captures/i18000.ppm), ou au premier FATAL ;
#                                        <durée> reste la limite
#   NEUF=1                               installation de zéro : la carte émulée du jeu est vidée avant
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"
NOM="$1"; DUREE="$2"; shift 2
RYU="${RYU_BUILD:-$OD_TOOLS/ryujinx/build}"
DONNEES="$HOME/ryujinx-instances/${INSTANCE:-odult}"
if [ -z "${NRO:-}" ]; then
  NRO="$ROOT/app/out/switch/renut_unpacked.nro"
  [ -f "$NRO" ] || NRO="$ROOT/app/out/switch/renut.nro"
fi
NRO_NOM="${NRO_NOM:-operation-darkness-nx.nro}"
BASE="${BASE:-$ROOT/app/opdarkness_switch.toml}"
OUT="$ROOT/out/ryujinx/$NOM"
[ -f "$NRO" ] || { echo "pas de $NRO"; exit 1; }
! "$PY" "$ROOT/sdk/switch_pack/pack_nro.py" --info "$NRO" | grep -q 'packed: ' || { echo "$NRO est compressé : prendre renut_unpacked.nro"; exit 1; }
[ -f "$OD_JEU/default.xex" ] || { echo "pas de $OD_JEU/default.xex"; exit 1; }
if [ ! -d "$DONNEES/system" ]; then
  mkdir -p "$(dirname "$DONNEES")"
  rsync -a --exclude 'sdcard/switch/*' --exclude 'Logs/*' --exclude 'games/*' "$HOME/.config/Ryujinx/" "$DONNEES/"
fi
SD="$DONNEES/sdcard/switch/operation-darkness-nx"
[ -z "${NEUF:-}" ] || rm -rf "$SD"
mkdir -p "$SD" "$OUT"
rm -rf "$OUT"/* "$SD/logs" "$SD/captures"
mkdir -p "$SD/captures"
cp "$NRO" "$SD/$NRO_NOM"
ln -sfn "$OD_JEU" "$SD/game_root"
# Sans micrologiciel, l'émulateur s'arrête dès que le menu de jeu demande les polices de la console (2026-12-30).
[ -n "$(ls "$DONNEES/bis/system/Contents/registered" 2>/dev/null)" ] || set -- "menu_shared_fonts = false" "$@"
# Les lignes données avant la première table ([input_p1]) : après, elles lui appartiendraient.
[ -z "${MANETTE:-}" ] || set -- "$@" "${CLE_MANETTE:-input_script} = \"$MANETTE\""
"$PY" - "$BASE" "$SD/opdarkness.toml" "$@" <<'PYEOF'
import re, sys, tomllib
base, sortie, lignes = sys.argv[1], sys.argv[2], sys.argv[3:]
cles = {l.split('=')[0].strip() for l in lignes}
t = open(base, encoding='utf-8').read().split('\n')
i = next((k for k, l in enumerate(t) if l.startswith('[')), len(t))
tete = [l for l in t[:i] if l.split('=')[0].strip() not in cles]
texte = '\n'.join(tete + lignes + [''] + t[i:])
tomllib.loads(texte)
open(sortie, 'w', encoding='utf-8').write(texte)
PYEOF
cp "$SD/opdarkness.toml" "$OUT/"
DISPLAY="$("$ROOT/tools/linux/ecran.sh")"; export DISPLAY
(cd "$RYU" && DOTNET_ROOT="$OD_TOOLS/dotnet10" exec timeout "$DUREE" ./Ryujinx ${SANS_GUI:+--no-gui --use-main-config} \
  -r "$DONNEES" "$SD/$NRO_NOM" > "$OUT/ryujinx.log" 2>&1) &
P=$!
if [ -n "${FENETRE:-}" ]; then
  (
    set -- $FENETRE
    t=$1; sleep "$t"
    while [ "$t" -le "$2" ] && kill -0 $P 2>/dev/null; do
      # La fenêtre de cet émulateur-ci : d'autres essais peuvent tourner sur le même écran.
      e="$(pgrep -P $P | head -1)"; w="$(xdotool search --all --pid "${e:-0}" --name "Operation Darkness|Ryujinx" 2>/dev/null | tail -1)"
      [ -n "$w" ] && xwd -silent -id "$w" > "$OUT/fenetre_$(printf %04d "$t").xwd" 2>/dev/null
      sleep "$3"; t=$((t + $3))
    done
  ) &
fi
if [ -n "${JUSQUA:-}" ]; then
  # Le journal est vidé chaque seconde : trois de plus, puis fin (timeout transmet le signal à l'émulateur).
  while kill -0 $P 2>/dev/null; do
    if [ -s "$SD/$JUSQUA" ] || grep -qs -E "FATAL" "$SD"/logs/*.log; then sleep 3; kill $P 2>/dev/null || true; break; fi
    sleep 1
  done
fi
wait $P || true
wait
for f in "$OUT"/fenetre_*.xwd; do
  [ -s "$f" ] || { rm -f "$f"; continue; }
  "$PY" "$ROOT/tools/linux/xwd2png.py" "$f" "${f%.xwd}.png" && rm -f "$f"
done
cp -r "$SD/logs" "$OUT/" 2>/dev/null || true
cp "$SD"/captures/* "$OUT/" 2>/dev/null || true
cp "$DONNEES"/sdcard/switch/rex_*.log "$OUT/" 2>/dev/null || true
echo "== $OUT"; ls "$OUT"
# Un essai sans journal ne prouve rien : le dire (un « 0 FATAL » sans journal a déjà trompé, 2026-11-03).
ls "$OUT"/logs/*.log >/dev/null 2>&1 || { echo "AUCUN JOURNAL du jeu : essai sans valeur"; exit 1; }
echo "FATAL : $(cat "$OUT"/logs/*.log | grep -c -E "FATAL|\[critical\]|Call to invalid" || true)"
grep -h -E "FATAL|\[critical\]|Call to invalid" "$OUT"/logs/*.log | cut -c1-220 | head -5 || true
# Un accès mémoire interdit arrête le jeu sans rien écrire dans son journal : seul celui de l'émulateur le dit (2026-12-31).
P="$(grep -a -c -E "Invalid memory access|Unhandled exception caught" "$OUT/ryujinx.log" || true)"
echo "PLANTAGE : $P ; images dessinées : $(cat "$OUT"/logs/*.log | grep -a "frame pacing" | grep -o -E "[0-9]+ game frames" | awk '{s += $1} END {print s + 0}')"
[ "$P" = 0 ] || grep -a -h -E "Invalid memory access|PC:.*renut|LR:.*renut" "$OUT/ryujinx.log" | cut -c1-160 | head -4
