# Environnement de compilation Linux du portage (lu par les autres scripts de tools/linux ; équivalent des .bat et .ps1 de
# la base, qui sont pour Windows). D'après ds2-nx/tools/linux : clang-20 sur le PC, devkitPro dans son image Docker
# officielle, DXC (version Linux de Microsoft) et SPIRV-Cross dans ~/workspace/_tools.
#
# À changer par l'environnement : OD_TOOLS, NVK_SDK, OD_DOCKER_IMAGE, OD_CC, OD_CXX, OD_PYTHON, OD_JEU, JOBS.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OD_TOOLS="${OD_TOOLS:-$HOME/workspace/_tools}"
# Seuls les en-têtes Vulkan servent : la version Switch n'a pas de pilote Vulkan (REXGLUE_SWITCH_NVK=OFF, deko3d seul).
NVK_SDK="${NVK_SDK:-$HOME/workspace/mesa-switch/nvk-sdk/opt/devkitpro/portlibs/switch}"
OD_DOCKER_IMAGE="${OD_DOCKER_IMAGE:-devkitpro/devkita64}"
OD_CC="${OD_CC:-clang-20}"
OD_CXX="${OD_CXX:-clang++-20}"
# Les outils de la base ont besoin du module xxhash : celui du système (incus), sinon l'environnement Python à part.
if [ -n "${OD_PYTHON:-}" ]; then PY="$OD_PYTHON"
elif python3 -c 'import xxhash' 2>/dev/null; then PY="$(command -v python3)"
else PY="$OD_TOOLS/python-ultimate/bin/python"; fi
DXC_DIR="${DXC_DIR:-$OD_TOOLS/dxc-1.8.2505.1}"
SPIRV_CROSS_SRC="${SPIRV_CROSS_SRC:-$OD_TOOLS/SPIRV-Cross}"
# Les fichiers du jeu (copie de l'utilisateur, jamais versionnée) : app/assets est un lien vers ce dossier.
OD_JEU="${OD_JEU:-$HOME/workspace/operation-darkness-nx/assets}"
JOBS="${JOBS:-$(nproc)}"
REXGLUE="${REXGLUE:-$ROOT/sdk/out/linux-amd64/rexglue}"

# Lance une commande dans le conteneur devkitPro, sous le compte de l'utilisateur, avec ~/workspace au même chemin (les
# dossiers de compilation contiennent des chemins absolus). python-conteneur : le module xxhash pour son Python 3.11
# (python3 -m pip install --target $OD_TOOLS/python-conteneur --python-version 3.11 --only-binary=:all: \
#  --platform manylinux2014_x86_64 xxhash).
od_conteneur() {
  docker run --rm -u "$(id -u):$(id -g)" -e HOME="$HOME" -e DEVKITPRO=/opt/devkitpro \
    -e PYTHONPATH="$OD_TOOLS/python-conteneur" \
    -v "$HOME/workspace:$HOME/workspace" -w "$ROOT" "$OD_DOCKER_IMAGE" bash -c "$*"
}

od_lien_jeu() {
  [ -f "$OD_JEU/default.xex" ] || { echo "pas de $OD_JEU/default.xex (OD_JEU)"; return 1; }
  [ -e "$ROOT/app/assets" ] || ln -s "$OD_JEU" "$ROOT/app/assets"
}
