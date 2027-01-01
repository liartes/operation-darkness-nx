#!/usr/bin/env bash
# Archive de la release : dist/operation-darkness-nx-<version>.zip, à extraire à la racine de la carte SD.
#
#   tools/linux/paquet_release.sh <renut.nro> <renut_unpacked.nro>
#
# Le .nro non compressé sert seulement aux contrôles (version, rien de personnel). La version vient de app/CMakeLists.txt.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
NRO="$(realpath "$1")"; CLAIR="$(realpath "$2")"
V="$(sed -n 's/^set(OPDARKNESS_VERSION "\([0-9.]*\)").*/\1/p' app/CMakeLists.txt)"; Z="$PWD/dist/operation-darkness-nx-$V.zip"
[ ! -e "$Z" ] || { echo "$Z existe déjà"; exit 1; }
python3 - "$NRO" "$CLAIR" "$V" "$(id -un)" <<'PYEOF'
import struct, sys
for chemin in sys.argv[1:3]:
    d = open(chemin, 'rb').read()
    asset = d[struct.unpack_from('<I', d, 0x18)[0]:]
    assert asset[:4] == b'ASET', chemin + ' : pas de nom ni d\'icône'
    _, icone, nacp, _ = struct.unpack_from('<QQQQ', asset, 8)
    nom, version = (asset[nacp + a:nacp + b].rstrip(b'\0').decode() for a, b in ((0, 0x200), (0x3060, 0x3070)))
    assert (nom, version) == ('Operation Darkness', sys.argv[3]) and icone, (chemin, nom, version, icone)
    for motif in (b'/home/' + sys.argv[4].encode(), sys.argv[4].encode() + b'@'):
        assert motif not in d, (chemin, motif)
print('nom, version, icône bons ; rien de personnel')
PYEOF
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT; S="$T/switch/operation-darkness-nx"; mkdir -p "$S/tools" dist
cp "$NRO" "$S/operation-darkness-nx.nro"; cp README.md LICENSE THIRD_PARTY_NOTICES.md "$S/"; cp tools/extract_xiso.py "$S/tools/"
(cd "$T" && python3 -c 'import shutil,sys; shutil.make_archive(sys.argv[1][:-4], "zip", ".", "switch")' "$Z")
python3 -m zipfile -l "$Z"; md5sum "$Z" "$NRO"
