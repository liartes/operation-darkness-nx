#!/usr/bin/env python3
"""Accroches Direct3D et positions du device : de Beautiful Katamari (XDK 2.0.5632, la base) à Operation Darkness (2.0.6534).

La base garde les adresses de Katamari. Ce script les remplace dans app/src/renut_engine/gpu, à partir de deux listes :
  tools/opdarkness_d3d_map.txt      <adresse Katamari> <adresse ici, ou - : pas d'accroche> <nom> <preuve>
  tools/opdarkness_d3d_offsets.txt  <fichier> <nom de constante, ou @position> <valeur Katamari> <valeur ici> <preuve>
Relançable : une ligne déjà déplacée est laissée. Après une fusion de la base, le relancer dit ce que la base a ajouté
(accroche sans ligne dans la liste : signalée, code 1 ; rien n'est deviné).

  python3 tools/opdarkness_d3d_remap.py [--essai]

Après un changement d'adresse : refaire tout tools/linux/codegen.sh (les appels directs contournent sinon l'accroche).
"""
import os
import re
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
GPU = os.path.join(os.path.dirname(ICI), 'app', 'src', 'renut_engine', 'gpu')
ACCROCHE = re.compile(r'^(\s*)BANJO_RENUT_(UNHOOKED_)?(HOOK(?:_RAW)?(?:_SHARED)?)\(sub_([0-9A-F]{8})(.*)$')


def liste(nom):
    for ligne in open(os.path.join(ICI, nom), encoding='utf-8'):
        if ligne.strip() and not ligne.startswith('#'):
            yield ligne.split(None, 4) if 'offsets' in nom else ligne.split(None, 3)


def main():
    essai = '--essai' in sys.argv
    carte, ici = {}, set()
    for champs in liste('opdarkness_d3d_map.txt'):
        assert champs[0] not in carte, champs[0] + ' deux fois'
        carte[champs[0]] = champs[1]
        if champs[1] != '-':
            assert champs[1] not in ici, champs[1] + ' : deux accroches'
            ici.add(champs[1])
    positions = {}
    for f, nom, avant, apres, *_ in liste('opdarkness_d3d_offsets.txt'):
        positions.setdefault(f, []).append((nom, avant, apres))
    faites = deja = 0
    inconnues, manquees = [], []
    for dossier, _, fichiers in os.walk(GPU):
        for nom in sorted(fichiers):
            if not nom.endswith(('.cpp', '.h')):
                continue
            chemin = os.path.join(dossier, nom)
            court = os.path.relpath(chemin, GPU)
            texte = open(chemin, encoding='utf-8', newline='').read()
            if '\nBANJO_RENUT_' not in texte and court not in positions:
                continue
            lignes = texte.split('\n')
            if court != 'banjo_renut_select.h' and court != 'guest/widescreen.cpp' and court != 'guest/photo_capture.cpp':
                for i, l in enumerate(lignes):
                    m = ACCROCHE.match(l)
                    if not m:
                        continue
                    a = m[4]
                    if a in ici and a not in carte:
                        deja += 1
                        continue
                    if a not in carte:
                        inconnues.append(f'{court}:{i + 1}: {l[:110]}')
                        continue
                    b = carte[a]
                    neuf = f'{m[1]}BANJO_RENUT_{"UNHOOKED_" if b == "-" else ""}{m[3]}(sub_{a if b == "-" else b}{m[5]}'
                    if neuf != l:
                        lignes[i] = neuf
                        faites += 1
                    else:
                        deja += 1
            # Les nombres écrits dans le code (@<nombre d'endroits>), hors commentaires, tous en une passe : 0x2FCC devient 0x2FD4,
            # qui est aussi une position de départ. Un nombre déplacé porte /*od*/.
            nombres = {x[1]: x for x in positions.get(court, ()) if x[0].startswith('@')}
            if nombres:
                motif = re.compile(r'(?<![0-9A-Za-z_.])(' + '|'.join(map(re.escape, nombres)) + r')(?![0-9A-Za-z_.])(?!/\*od)')
                vus = dict.fromkeys(nombres, 0)

                def change(m):
                    vus[m[1]] += 1
                    return nombres[m[1]][2] + '/*od*/'
                for i, l in enumerate(lignes):
                    code, sep, note = l.partition('//')
                    if code.strip():
                        lignes[i] = motif.sub(change, code) + sep + note
                total = '\n'.join(l.partition('//')[0] for l in lignes)
                for v, (c, avant, apres) in nombres.items():
                    en_place = len(re.findall(r'(?<![0-9A-Za-z_.])' + apres + r'/\*od\*/', total))
                    if en_place != int(c[1:]):
                        manquees.append(f'{court}: {avant} -> {apres} : {en_place} endroits, {c[1:]} attendus')
                    faites += vus[v]
                    deja += en_place - vus[v]
            for c, avant, apres in positions.get(court, ()):
                if c.startswith('@'):
                    continue
                motif = re.compile(r'(\bconstexpr \w+ ' + re.escape(c) + r'(?:\[\])? = )(\{[^}]*\}|[^;,]+)')
                trouve = [i for i, l in enumerate(lignes) if motif.search(l)]
                if len(trouve) != 1:
                    manquees.append(f'{court}: {c} : {len(trouve)} définitions')
                    continue
                v = motif.search(lignes[trouve[0]])[2].replace(' ', '')
                if v == apres:
                    deja += 1
                elif v == avant:
                    lignes[trouve[0]] = motif.sub(lambda m: m[1] + apres.replace(',', ', '), lignes[trouve[0]])
                    faites += 1
                else:
                    manquees.append(f'{court}: {c} = {v}, {avant} attendu')
            neuf = '\n'.join(lignes)
            if neuf != texte and not essai:
                open(chemin, 'w', encoding='utf-8', newline='').write(neuf)
    print(f'{faites} remplacements, {deja} déjà en place, {len(inconnues)} accroches inconnues, {len(manquees)} positions à revoir')
    for x in inconnues + manquees:
        print('  À VOIR', x)
    return 1 if inconnues or manquees else 0


if __name__ == '__main__':
    sys.exit(main())
