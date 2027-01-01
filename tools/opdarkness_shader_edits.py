#!/usr/bin/env python3
"""Operation Darkness : les deux allègements de shaders de la 1.0.0, sur le HLSL de cette base.

Lancé par app/src/renut_engine/gpu/gpu.cmake entre les deux passages de XenosRecomp, après tools/renut_early_alpha.py, sur le
dossier que BANJO_HLSL_OVERRIDE relit. Validés par l'utilisateur sur la console avec la 1.0.0 (src/od_retouches.cpp, branche renut).

--flou 1 : flou de profondeur de champ (PS 08FB9ABD43FE7C0C). Le jeu lit, pour 5 points (le pixel et 4 voisins écartés selon la
    profondeur), la profondeur (s3), l'image nette (s1) et l'image floue (s2), mélange net -> flou selon |2 z - 1|, puis fait la
    moyenne pondérée : 15 lectures par pixel. Ici le mélange du seul point central : 3 lectures, le même flou, des transitions un peu
    plus franches au bord des objets. 2 : comparaison, moitié gauche du jeu, moitié droite allégée. 0 : le shader du jeu.
--ombres 1 : ombres portées (PS 4C5CFD54864D90BF, EC78065CF82CFB45). Le jeu redessine des morceaux de terrain par personnage ;
    98 % des pixels tramés sont hors de la zone de la carte d'ombres (TEXCOORD2.xy / z hors de [0, 1], ou z <= 0) et ne changent
    rien. Ici ils s'arrêtent avant toute lecture de texture (marge de 3 % pour le filtrage au bord). GPU de la console en combat
    720p, 1.0.0 : 44-48 -> 22-25 ms par image. 0 : les shaders du jeu.

--glsl : le dossier est celui du GLSL de deko3d (après deko3d_glsl_opt.py). Les deux shaders d'ombres sortent vraiment à cet arrêt
    (`discard; return;`) : uam ne met aucun branchement après un discard, les 160 instructions qui suivent étaient parcourues
    pour chaque pixel rejeté (Lite, 2026-12-30 : 3,75 millions de pixels et 3,2 ms par image). Leurs deux shaders de sommets
    écrivent la distance aux 5 plans de la zone (gl_ClipDistance 1 à 5) : plume_deko3d (DK_CULL_PLANES, od_ombres_triangles) fait
    écarter par le GPU les triangles dont les trois sommets sont hors du même plan. Rien n'est découpé, donc la profondeur des
    autres ne change pas (la découpe de la 1.0.0, mode 1, scintillait) ; tous leurs pixels auraient été rejetés : même image.

--moyenne 1 : réduction 4x4 de l'image (PS E3871126342211F6) : 16 lectures sans filtre, une par point ; ici 4 lectures au filtre linéaire,
    chacune entre quatre points, dont elle rend la moyenne. Deux moitiés : le HLSL, puis (--glsl) le filtre du moteur à la place de celui
    du jeu. Seulement pour deko3d : sur PC (Vulkan) le filtre resterait celui du jeu. Image approuvée par l'utilisateur (2026-12-30).

Un shader absent du dossier est passé ; un shader qui n'a plus la forme attendue est une erreur (code 1).
Usage : opdarkness_shader_edits.py <dossier hlsl> [--flou 0|1|2] [--ombres 0|1]
        opdarkness_shader_edits.py <dossier glsl> --glsl [--ombres 0|1]
"""
import argparse
import os
import re
import sys

FLOU = 'ps_08fb9abd43fe7c0c.hlsl'
FLOU_DEBUT = '\tr6.y = tfetch2D(nSampler3_Texture2DDescriptorIndex'
FLOU_FIN = '\toC0.w = 1.0;'
OMBRES = ('ps_4c5cfd54864d90bf.hlsl', 'ps_ec78065cf82cfb45.hlsl')
OMBRES_DEBUT = '\tCubeMapData cubeMapData = (CubeMapData)0;\n'
MARQUE = '// opdarkness_shader_edits.py'
OMBRES_AJOUT = f'''\t{MARQUE} : hors de la zone de la carte d'ombres, rien à assombrir
\t{{
\t\t// x ou y hors de [-0,03 z, 1,03 z], ou z <= 0 : un seul test (|x - z/2| ou |y - z/2| >= 0,53 z).
\t\tconst float3 t = iTexCoord2.xyz;
\t\tif (max(abs(t.x - 0.5 * t.z), abs(t.y - 0.5 * t.z)) >= 0.53 * t.z)
\t\t\tdiscard;
\t}}
'''


def lecture(s, coord, champs):
    return (f'tfetch2D(nSampler{s}_Texture2DDescriptorIndex, nSampler{s}_SamplerDescriptorIndex, {coord}, '
            f'float2(0, 0)).{champs}')


def flou(t, mode):
    if t.count(FLOU_DEBUT) != 1 or t.count(FLOU_FIN) != 1 or t.index(FLOU_FIN) < t.index(FLOU_DEBUT):
        return None
    debut, fin = t.index(FLOU_DEBUT), t.index(FLOU_FIN)
    if mode == 2:
        return (t[:fin] + f'''\t[branch] if (iPos.x >= 640.0) {{ {MARQUE}
\t\tfloat zc = {lecture(3, 'iTexCoord0.xy', 'x')};
\t\tfloat3 bc = {lecture(2, 'iTexCoord0.xy', 'xyz')};
\t\tfloat3 sc = {lecture(1, 'iTexCoord0.xy', 'xyz')};
\t\toC0.xyz = (bc * c252.yyy + -sc) * abs(zc * 2.0 + -1.0) + sc;
\t}}
\tif (abs(iPos.x - 640.0) < 1.0) oC0.xyz = float3(1.0, 0.85, 0.0);
''' + t[fin:])
    return (t[:debut] + f'''\t{MARQUE} : le point central seul
\tr6.y = {lecture(3, 'r0.xy', 'x')};
\tr4.xyz = {lecture(2, 'r0.xy', 'xyz')};
\tr8.xyz = {lecture(1, 'r0.xy', 'xyz')};
\toC0.xyz = (r4.xyz * c252.yyy + -r8.xyz) * abs(r6.y * 2.0 + -1.0) + r8.xyz;
''' + t[fin:])


def ombres(t):
    if t.count(OMBRES_DEBUT) != 1 or 'iTexCoord2 : TEXCOORD2' not in t:
        return None
    return t.replace(OMBRES_DEBUT, OMBRES_DEBUT + OMBRES_AJOUT)


MOYENNE = 'ps_e3871126342211f6.hlsl'
MOYENNE_DEBUT = '\tr14.xy = r0.xy + g_avSampleOffsets(0).xy;\n'
MOYENNE_FIN = '\toC0.xyzw = renutXMul(r0.xyzw, c255.xxxx);'


def moyenne(t):
    if t.count(MOYENNE_DEBUT) != 1 or t.count(MOYENNE_FIN) != 1 or t.index(MOYENNE_FIN) < t.index(MOYENNE_DEBUT):
        return None

    def carre(a, b):
        return lecture(1, f'r0.xy + 0.5 * (g_avSampleOffsets({a}).xy + g_avSampleOffsets({b}).xy)', 'xyzw')
    return (t[:t.index(MOYENNE_DEBUT)] + f'\t{MARQUE} : quatre lectures filtrées pour seize\n\tr0.xyzw = 4.0 * ({carre(0, 5)}\n'
            f'\t\t+ {carre(2, 7)}\n\t\t+ {carre(8, 13)}\n\t\t+ {carre(10, 15)});\n' + t[t.index(MOYENNE_FIN):])


def filtre(t):
    return t.replace(' texb=0:0:384\n', ' texb=0:0:65535\n') if t.count(' texb=0:0:384\n') == 1 else None


def sortie(t):
    # Le test peut être nommé avant le if : on part de la constante 0,53, propre à notre ajout.
    i = t.find('0.52999', t.find('void main()'))
    j = t.find('discard;', i)
    if i < 0 or j < 0 or t.count('0.52999') != 1 or t[i:j].count('{') != 1:
        return None
    t = t[:j] + 'discard;\n        return; ' + MARQUE + t[j + len('discard;'):]
    return t.replace('\nvoid main()', '\n#define DK_CULL_PLANES 5\nvoid main()', 1)


OMBRES_VS = ('vs_A75DAE485A8C8B7B.glsl', 'vs_E45C1440418E62B8.glsl')
SORTIE_T2 = re.compile(r'out_var_TEXCOORD2 = vec4\((_\d+)\.x, \1\.y, \1\.z, [^;]*\);')


def plans(t):
    # Les 5 plans de la zone, avec les mêmes bords que l'arrêt des pixel shaders : négatif dehors.
    m = SORTIE_T2.findall(t)
    fin = t.rstrip()
    if len(m) != 1 or t.count('out float gl_ClipDistance[1];') != 1 or not fin.endswith('}'):
        return None
    t2 = m[0]
    t = fin[:-1].replace('out float gl_ClipDistance[1];', 'out float gl_ClipDistance[6];\n#define DK_CULL_PLANES 5')
    return t + f'''    {MARQUE} : triangles entièrement hors de la zone de la carte d'ombres
    gl_ClipDistance[1u] = {t2}.x + 0.03 * {t2}.z;
    gl_ClipDistance[2u] = 1.03 * {t2}.z - {t2}.x;
    gl_ClipDistance[3u] = {t2}.y + 0.03 * {t2}.z;
    gl_ClipDistance[4u] = 1.03 * {t2}.z - {t2}.y;
    gl_ClipDistance[5u] = {t2}.z;
}}
'''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('dossier')
    ap.add_argument('--flou', type=int, default=1, choices=(0, 1, 2))
    ap.add_argument('--ombres', type=int, default=1, choices=(0, 1))
    ap.add_argument('--moyenne', type=int, default=1, choices=(0, 1))
    ap.add_argument('--glsl', action='store_true')
    a = ap.parse_args()
    if a.glsl:
        travaux = [(n.replace('.hlsl', '').upper().replace('PS_', 'ps_') + '.glsl', sortie) for n in OMBRES] if a.ombres else []
        travaux += [(n, plans) for n in OMBRES_VS] if a.ombres else []
        travaux += [('ps_E3871126342211F6.glsl', filtre)] if a.moyenne else []
        return appliquer(a.dossier, travaux)
    travaux = [(FLOU, lambda t: flou(t, a.flou))] if a.flou else []
    travaux += [(n, ombres) for n in OMBRES] if a.ombres else []
    travaux += [(MOYENNE, moyenne)] if a.moyenne else []
    return appliquer(a.dossier, travaux)


def appliquer(dossier, travaux):
    faits, mauvais = 0, 0
    for nom, f in travaux:
        chemin = os.path.join(dossier, nom)
        if not os.path.exists(chemin):
            print(f'opdarkness_shader_edits: {nom} absent')
            continue
        t = open(chemin, encoding='utf-8').read()
        if MARQUE in t:
            continue
        neuf = f(t)
        if neuf is None:
            print(f"opdarkness_shader_edits: {nom} n'a plus la forme attendue", file=sys.stderr)
            mauvais += 1
            continue
        open(chemin, 'w', encoding='utf-8', newline='').write(neuf)
        faits += 1
    print(f'opdarkness_shader_edits: {faits} shaders allégés')
    return 1 if mauvais else 0


if __name__ == '__main__':
    sys.exit(main())
