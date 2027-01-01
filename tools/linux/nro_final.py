#!/usr/bin/env python3
"""opdarkness - dernière étape de build_switch.sh : le .nro à distribuer.

    python3 tools/linux/nro_final.py <dossier de compilation> [--niveau 19]

1. Le dossier personnel (nom du compte) sort du .nro : __FILE__ l'y met pour les lignes du journal. Remplacé par autant de caractères, rien
   ne bouge (ds2-nx).
2. Port 2257 de la base : renut.nro est un petit chargeur avec le programme compressé dedans. La compression se fait ici et non dans la
   compilation : le nettoyage doit passer avant (dans le programme compressé, plus rien ne se cherche), et le conteneur n'a pas zstd.
   renut_unpacked.nro reste à côté : le même programme non compressé, pour l'émulateur et pour les recherches dans le .nro.
"""
import argparse
import os
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, '..', '..', 'sdk', 'switch_pack'))
import pack_nro  # noqa: E402


def lire(chemin):
    with open(chemin, 'rb') as f:
        return f.read()


def nettoyer(data, home):
    compte = os.path.basename(home)
    neutre = os.path.dirname(home) + b'/' + (b'builder' + b'_' * len(compte))[:len(compte)]
    n = data.count(home + b'/')
    return data.replace(home + b'/', neutre + b'/'), n, compte


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('dossier')
    ap.add_argument('--niveau', type=int, default=19)
    a = ap.parse_args()
    home = os.fsencode(os.path.expanduser('~').rstrip('/'))
    clair = os.path.join(a.dossier, 'renut_unpacked.nro')
    final = os.path.join(a.dossier, 'renut.nro')
    chargeur = os.path.join(a.dossier, 'rex_pack_loader', 'loader.bin')
    compresse = os.path.exists(clair) and os.path.exists(chargeur)
    source = clair if compresse else final  # -DREXGLUE_NRO_PACK=OFF : renut.nro seul
    data, n, compte = nettoyer(lire(source), home)
    if n:
        pack_nro.write(source, data)
    print('%s : dossier personnel remplacé %d fois, %d restant' % (os.path.basename(source), n, data.count(compte)))
    if not compresse:
        return 0
    if not n and pack_nro.params(lire(final)) and os.path.getmtime(final) >= os.path.getmtime(clair):
        print('renut.nro : déjà compressé')
        return 0
    try:
        sortie = pack_nro.packed(data, lire(chargeur), a.niveau, 33)
        if pack_nro.unpacked(sortie) != data:
            raise pack_nro.Refused('le programme compressé ne redonne pas le même')
    except pack_nro.NoZstd:
        # Sans zstd, renut.nro est la copie faite par la compilation, avant le nettoyage : la remplacer par la version nettoyée.
        pack_nro.write(final, data)
        print('renut.nro NON COMPRESSÉ : ni module Python ni programme zstd ici')
        return 0
    except pack_nro.Refused as e:
        os.remove(final)
        print('renut.nro : %s' % e)
        return 2
    pack_nro.write(final, sortie)
    print('renut.nro : %.1f Mo compressés en %.1f Mo' % (len(data) / 1e6, len(sortie) / 1e6))
    return 0


if __name__ == '__main__':
    sys.exit(main())
