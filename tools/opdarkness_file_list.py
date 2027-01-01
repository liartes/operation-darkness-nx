#!/usr/bin/env python3
"""Écrit app/src/opdarkness/od_fichiers_liste.inc : nom, taille et début du SHA-256 (8 octets) de chaque fichier du disque, que la console
compare à la copie du joueur au premier lancement (app/src/opdarkness/od_fichiers.cpp). Seulement des noms et des sommes de contrôle :
rien du contenu des fichiers. Sur le modèle de tools/make_file_list.py de ds2-nx (2026-12-04).

Lit l'image disque elle-même (tools/extract_xiso.py), pas une copie extraite que le jeu a pu compléter.
Usage : opdarkness_file_list.py <image.iso> [--comparer <dossier>]
"""
import argparse
import hashlib
import os
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, ICI)
import extract_xiso as x  # noqa: E402

# Sur le disque, mais jamais lu par le portage.
INUTILES = ('$SystemUpdate/',)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('iso')
    ap.add_argument('--comparer', help='dossier extrait à vérifier contre la liste')
    a = ap.parse_args()
    lignes, ecarts = [], 0
    with open(a.iso, 'rb') as f:
        base = x.find_partition(f)
        f.seek(base + 32 * x.SECTOR + 20)
        secteur, taille = struct.unpack('<II', f.read(8))
        entrees = []
        x.walk(f, base, secteur, taille, '', entrees)
        for nom, sec, t in sorted(entrees):
            nom = nom.replace(os.sep, '/')
            if sec is None or nom.startswith(INUTILES):
                continue
            h = hashlib.sha256()
            f.seek(base + sec * x.SECTOR)
            reste = t
            while reste:
                bloc = f.read(min(reste, 1 << 22))
                if not bloc:
                    raise SystemExit(f'{nom} : image disque coupée')
                h.update(bloc)
                reste -= len(bloc)
            somme = h.hexdigest()[:16].upper()
            lignes.append(f'{{"{nom}", {t}, 0x{somme}ull}},')
            if a.comparer:
                p = os.path.join(a.comparer, nom)
                ok = os.path.isfile(p) and os.path.getsize(p) == t
                if ok:
                    with open(p, 'rb') as g:
                        ok = hashlib.file_digest(g, 'sha256').hexdigest()[:16].upper() == somme
                if not ok:
                    ecarts += 1
                    print(f'{nom} : différent ou absent')
    sortie = os.path.join(os.path.dirname(ICI), 'app', 'src', 'opdarkness', 'od_fichiers_liste.inc')
    with open(sortie, 'w', encoding='utf-8', newline='\n') as g:
        g.write('// Fait par tools/opdarkness_file_list.py : {nom, taille, 8 premiers octets du SHA-256}.\n' + '\n'.join(lignes) + '\n')
    print(f'{sortie} : {len(lignes)} fichiers' + (f', {ecarts} écarts avec {a.comparer}' if a.comparer else ''))
    return 1 if ecarts else 0


if __name__ == '__main__':
    sys.exit(main())
