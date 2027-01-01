#!/bin/sh
# Écran virtuel pour les essais sur la machine distante sans moniteur (ssh incus) : weston sans sortie
# (--backend=headless, rendu GL) avec Xwayland. Xvfb ne suffit pas : sans DRI3, Vulkan n'y présente pas d'image.
# Les jeux et Ryujinx y rendent sur son GPU. Affiche le DISPLAY à utiliser (:N) ; ne relance pas weston s'il tourne.
# Usage : export DISPLAY=$(tools/distant/ecran.sh)
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
LOG=/tmp/weston-essais.log
if ! pgrep -u "$(id -u)" -f "weston --backend=headless.*wl-essais" >/dev/null; then
  nohup weston --backend=headless --renderer=gl --xwayland --socket=wl-essais --width=1920 --height=1080 \
    >"$LOG" 2>&1 &
  for _ in 1 2 3 4 5 6 7 8 9 10; do
    grep -q "xserver listening on display" "$LOG" 2>/dev/null && break
    sleep 0.5
  done
fi
sed -n 's/.*xserver listening on display \(:[0-9]*\).*/\1/p' "$LOG" | tail -1
