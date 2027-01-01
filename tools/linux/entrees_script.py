#!/usr/bin/env python3
"""Fichier d'entrées pour --od_rejouer (app/src/opdarkness/od_enregistreur.cpp) à partir d'un scénario de manette en secondes.

Le même fichier se rejoue dans la 1.0.0 et dans cette base, repéré par numéro d'image (--od_rejeu_horloge=images) : avec une vblank
par image (--od_vblank_par_image ici, --vblank_per_swap dans la 1.0.0), les deux versions reçoivent les mêmes boutons aux mêmes images.

Usage : entrees_script.py "3:start,32:a,153-153.4:stick_haut,..." > fichier     (1 s = 60 images ; appui de 0,2 s, ou début-fin)
"""
import sys

BOUTONS = {'start': (0x0010, 0x5814), 'back': (0x0020, 0x5815), 'a': (0x1000, 0x5800), 'b': (0x2000, 0x5801),
           'x': (0x4000, 0x5802), 'y': (0x8000, 0x5803), 'haut': (0x0001, 0x5810), 'bas': (0x0002, 0x5811),
           'gauche': (0x0004, 0x5812), 'droite': (0x0008, 0x5813), 'lb': (0x0100, 0x5805), 'rb': (0x0200, 0x5804)}
STICKS = {'stick_haut': ((0, 32767, 0, 0), 0x5820), 'stick_bas': ((0, -32767, 0, 0), 0x5821),
          'stick_droite': ((32767, 0, 0, 0), 0x5822), 'stick_gauche': ((-32767, 0, 0, 0), 0x5823),
          'stickd_haut': ((0, 0, 0, 32767), 0x5830), 'stickd_bas': ((0, 0, 0, -32767), 0x5831),
          'stickd_droite': ((0, 0, 32767, 0), 0x5832), 'stickd_gauche': ((0, 0, -32767, 0), 0x5833)}


def main():
    evenements = []  # (image, appui, nom)
    for e in sys.argv[1].strip().split(','):
        temps, nom = e.split(':')
        nom = nom.lower()
        if nom not in BOUTONS and nom not in STICKS:
            sys.exit(f'bouton inconnu : {nom}')
        debut, _, fin = temps.partition('-')
        d = round(float(debut) * 60)
        f = round(float(fin) * 60) if fin else d + 12
        evenements += [(d, 1, nom), (f, 0, nom)]
    evenements.sort(key=lambda x: (x[0], x[1]))
    print('# opdarkness : entrées de la manette (tools/linux/entrees_script.py)')
    for j in range(4):
        print(f'E 1 0 {j} {"0" if j == 0 else "48F"} 0000 0 0 0 0 0 0 1')
    tenus = []
    for image, appui, nom in evenements:
        if appui:
            tenus.append(nom)
        elif nom in tenus:
            tenus.remove(nom)
        boutons = 0
        axes = [0, 0, 0, 0]
        for t in tenus:
            if t in BOUTONS:
                boutons |= BOUTONS[t][0]
            else:
                axes = [a or b for a, b in zip(axes, STICKS[t][0])]
        ms = image * 1000 // 60
        code = (BOUTONS.get(nom) or STICKS.get(nom))[1]
        print(f'E {image} {ms} 0 0 {boutons:04X} 0 0 {axes[0]} {axes[1]} {axes[2]} {axes[3]} {image}')
        print(f'K {image} {ms} 0 0 {code:04X} 0000 {1 if appui else 2:04X} 0 {image}')


if __name__ == '__main__':
    main()
