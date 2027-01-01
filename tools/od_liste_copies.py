#!/usr/bin/env python3
"""Liste des copies en masse (app/src/cpu/hot/localized_bulk.txt) à partir des profils de console de la 1.0.0.

  PATH=<dossier avec aarch64-none-elf-nm>:$PATH python3 tools/od_liste_copies.py PROFIL ELF [PROFIL ELF ...] [options de switch_hot_bulk.py]

C'est tools/switch_hot_bulk.py de la base, à une chose près : dans la 1.0.0 les copies s'appellent od::hot::n_XXXXXXXX ou
sa2::hot::n_XXXXXXXX, que l'outil range dans le code de la console. Elles comptent ici comme du code du jeu à copier. À ne plus utiliser
avec un profil d'un .nro de la branche ultimate : là, switch_hot_bulk.py --merge suffit."""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import switch_hot_bulk as b
ANCIENNE = re.compile(r'_ZN(?:2od|3sa2)3hot10n_([0-9A-F]{8})')
origine = b.demangled_kind
def genre(name, by_name, in_place=frozenset()):
    m = ANCIENNE.match(name)
    return ('gen', 'sub_' + m.group(1)) if m else origine(name, by_name, in_place)
b.demangled_kind = genre
b.main()
