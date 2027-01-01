#!/usr/bin/env python3
"""opdarkness - la traduction des shaders par la console (app/src/opdarkness/shaders) contre les scripts de la base.

  tools/od_chaine_verif.py <dossier .etapes>

<dossier .etapes> : la sortie de « od_chaine_deko3d --textes <GLSL Vulkan de la chaîne> ». Chaque étape est refaite par
tools/deko3d_glsl.py, tools/deko3d_glsl_opt.py et tools/opdarkness_shader_edits.py à partir du texte que le C++ avait avant elle : tout doit être identique octet par
octet, et aucune autre passe du script ne doit agir."""
import collections
import difflib
import os
import re
import sys
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deko3d_glsl  # noqa: E402
import deko3d_glsl_opt as opt  # noqa: E402
import opdarkness_shader_edits as edits  # noqa: E402

# Pas faites sur la console : 1409 et 945 sont des essais ; l'écriture en mémoire est mise à plat dans le HLSL.
LAISSEES = {'clampcensus', 'expparts', 'expwin', 'expflat'}
AVEC_NOM = {'gpr32', 'mingprs', 'lightbranch', 'maskgate', 'nullps', 'skinonce', 'nofxaa', 'noearly', 'twinsel', 'mbhalf', 'alphatexel',
            'pointstrip'}
JOINTES = {'nan7e3': 'clamp7e3'}  # deux passes du script, une en C++


def passe(nom, fn, t, etage, empreinte):
    return fn(t, etage) if nom == 'vskill' else fn(t, empreinte) if nom in AVEC_NOM else fn(t)


def un(args):
    etapes, nom = args
    etage = 'frag' if nom[0] in 'pP' else 'vert'
    brut = open(os.path.join(etapes, nom + '.etapes'), encoding='utf-8', newline='').read()
    cpp = collections.OrderedDict((x.split('\n', 1)[0], x.split('\n', 1)[1]) for x in brut.split('\x01')[1:])
    ecarts, agit, laissees = [], [], []
    ref, _ = deko3d_glsl.convert(cpp['vk'], etage, deko3d_glsl.DEFAULT_UBO_MAP, 'handle')
    t = cpp['conversion']
    if ref != t:
        ecarts.append(('conversion', ref, t))
    noms = opt.DEFAULT.split(',')
    liste = [(p, fn) for p, fn in opt.PASSES if p in noms and opt.STAGE_OF.get(p, etage) == etage]
    k = 0
    while k < len(liste):
        p, fn = liste[k]
        u = passe(p, fn, t, etage, nom[3:].upper())
        k += 1
        while k < len(liste) and JOINTES.get(liste[k][0]) == p:
            u = liste[k][1](u)
            k += 1
        if p in LAISSEES:
            if u != t:
                laissees.append(p)
            continue
        c = cpp.get(p, t)
        if u != t:
            agit.append(p)
        if u != c:
            ecarts.append((p, u, c))
        t = c
    fichier = nom[:3] + nom[3:].upper() + '.glsl'
    f = edits.plans if fichier in edits.OMBRES_VS else edits.sortie if fichier[:-5].lower() + '.hlsl' in edits.OMBRES else None
    if fichier[:-5].lower() + '.hlsl' == edits.MOYENNE:
        f = edits.filtre
    if f:
        agit.append('retouches')
        if f(t) != cpp.get('retouches'):
            ecarts.append(('retouches', f(t) or 'forme inattendue', cpp.get('retouches', 'absente')))
    return nom, ecarts, agit, laissees


def main():
    etapes = sys.argv[1]
    noms = sorted(f[:-7] for f in os.listdir(etapes) if f.endswith('.etapes'))
    n_ecarts, agit, laissees, montres = collections.Counter(), collections.Counter(), collections.Counter(), set()
    with ProcessPoolExecutor(int(os.environ.get('JOBS', '8'))) as ex:
        for nom, ecarts, a, l in ex.map(un, [(etapes, n) for n in noms], chunksize=2):
            agit.update(a)
            laissees.update(l)
            for p, ref, c in ecarts:
                n_ecarts[p] += 1
                if p not in montres:
                    montres.add(p)
                    print(f'--- {p} : {nom} (- script, + C++)')
                    for x in list(difflib.unified_diff(ref.split('\n'), c.split('\n'), lineterm='', n=1))[2:24]:
                        print('   ', re.sub(r'(.{400}).*', r'\1...', x))
    print(f'{len(noms)} shaders ; passes qui agissent :', ' '.join(f'{p}:{n}' for p, n in agit.items()))
    print('laissées :', ' '.join(f'{p}:{n}' for p, n in laissees.items()) or 'aucune')
    print('écarts :', ' '.join(f'{p}:{n}' for p, n in n_ecarts.items()) or 'aucun')
    return 1 if n_ecarts else 0


if __name__ == '__main__':
    sys.exit(main())
