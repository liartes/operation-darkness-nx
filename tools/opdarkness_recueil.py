#!/usr/bin/env python3
"""opdarkness - le recueil des pipelines intégré au .nro (app/src/opdarkness/shaders/od_recueil.inc), sur le modèle de ds2-nx
(tools/ds2_pipeline_base.py) : les variantes de shaders que les parties déjà jouées ont demandées sont compilées pendant
l'installation, pas pendant la première partie du joueur.

  python3 tools/opdarkness_recueil.py LISTE [LISTE ...]      (pipeline_list.bin de la console ou de Ryujinx, version de la base)

--sans=ANCIENNE : laisse de côté ce qui vient de cette liste d'une version plus ancienne. Une console mise à jour depuis la 1.0.0 garde
en tête de sa liste les 256 pipelines de la 1.0.0, convertis, avec des formats de sommets que ce moteur ne demande jamais (2027-01-01).

Réunit les listes et le recueil déjà là (--neuf : sans lui), chaque pipeline une fois, sans les bits des essais A/B. Un pipeline noté en
pleine définition est ajouté aussi sous sa forme de définition réduite (540p, 360p) : seul le bit 31 de fetch_pad change (vérifié sur la
Lite : 67 des 68 pipelines qui manquaient au premier recueil). Un pipeline = empreintes
de deux shaders, réglages de dessin, format des sommets : ni code ni donnée du jeu. Compressé par la commande zstd.
À refaire quand la base change kListVersion : le jeu ignore un recueil d'une autre version et le dit au journal."""
import os
import re
import struct
import subprocess
import sys

RACINE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RACINE, 'tools'))
from deko3d_variant_cache import OFF_ALPHA_FUNC, OFF_FETCH_PAD  # noqa: E402
from pipeline_list_merge import records  # noqa: E402

OFF_RESERVED = OFF_ALPHA_FUNC + 4  # PipelineKey::reserved (render/pipeline.h)
SORTIE = os.path.join(RACINE, 'app', 'src', 'opdarkness', 'shaders', 'od_recueil.inc')


def ancien():
    if not os.path.exists(SORTIE):
        return None
    octets = bytes(int(x) for x in re.findall(r'\d+', open(SORTIE).read().split('kRecueil[] = {')[1]))
    chemin = SORTIE + '.tmp'
    open(chemin, 'wb').write(subprocess.run(['zstd', '-d', '-q', '-c'], input=octets, stdout=subprocess.PIPE, check=True).stdout)
    try:
        return records(chemin)
    finally:
        os.remove(chemin)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    lots = [(p, records(p)) for p in args]
    for a in sys.argv[1:]:
        if a.startswith('--sans='):
            _, (_, n, _), vieux = records(a[7:])
            vieux = {r[4:4 + n] for r in vieux}  # la conversion garde le début de la clé tel quel
            lots = [(p, (t, f, [r for r in l if r[4:4 + n] not in vieux])) for p, (t, f, l) in lots]
    if '--neuf' not in sys.argv:
        a = ancien()
        lots = ([('recueil actuel', a)] if a else []) + lots
    if not lots:
        sys.exit(__doc__)
    tete, forme, vus, tous = lots[0][1][0], lots[0][1][1], set(), []
    for nom, (_, f, enregistrements) in lots:
        if f != forme:
            sys.exit(f'{nom} : version ou taille de clé différente {f}, attendu {forme}')
        neufs = 0
        for r in enregistrements:
            reserve, = struct.unpack_from('<I', r, 4 + OFF_RESERVED)
            r = r[:4 + OFF_RESERVED] + struct.pack('<I', reserve & ~7) + r[4 + OFF_RESERVED + 4:]
            if r not in vus:
                vus.add(r)
                tous.append(r)
                neufs += 1
        print(f'{nom} : {len(enregistrements)} pipelines, {neufs} nouveaux')
    jumeaux = 0
    for r in list(tous):
        mot, = struct.unpack_from('<I', r, 4 + OFF_FETCH_PAD)
        j = r[:4 + OFF_FETCH_PAD] + struct.pack('<I', mot & 0x7FFFFFFF) + r[4 + OFF_FETCH_PAD + 4:]
        if j not in vus:
            vus.add(j)
            tous.append(j)
            jumeaux += 1
    print(f'définition réduite : {jumeaux} pipelines ajoutés')
    tous.sort(key=lambda r: (r[12:20], r))  # par pixel shader : fichier stable, mieux compressé
    brut = tete + b''.join(tous)
    z = subprocess.run(['zstd', '-19', '--ultra', '-q', '-c'], input=brut, stdout=subprocess.PIPE, check=True).stdout
    with open(SORTIE, 'w') as f:
        f.write(f'// Fait par tools/opdarkness_recueil.py : ne pas modifier. {len(tous)} pipelines (empreintes et réglages de dessin), zstd.\n')
        f.write(f'constexpr size_t kRecueilTaille = {len(brut)};\nconstexpr unsigned char kRecueil[] = {{\n')
        for i in range(0, len(z), 40):
            f.write(','.join(str(b) for b in z[i:i + 40]) + ',\n')
        f.write('};\n')
    print(f'{SORTIE} : {len(tous)} pipelines, {len(brut)} octets, {len(z)} compressés')


if __name__ == '__main__':
    main()
