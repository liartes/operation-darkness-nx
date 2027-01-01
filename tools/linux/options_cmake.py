#!/usr/bin/env python3
"""Réglages de compilation restés en arrière : CMake garde dans CMakeCache.txt la valeur d'avant quand la base change un défaut.

  python3 tools/linux/options_cmake.py [dossier de compilation...]     (par défaut app/out/pc et app/out/switch)

Écrit chaque option() dont la valeur gardée n'est pas le défaut du code : voulue (donnée par un script ou à la main) ou oubliée. À lancer
après chaque reprise de la base (2026-12-30 : RENUT_RSQRT_ONE_STEP, passé à OFF par le port 2241, restait à ON)."""
import glob, os, re, sys
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
F = [os.path.join(R, 'app', 'CMakeLists.txt'), os.path.join(R, 'sdk', 'CMakeLists.txt'), os.path.join(R, 'sdk', 'thirdparty', 'CMakeLists.txt')]
F += glob.glob(R + '/app/cmake/*.cmake') + glob.glob(R + '/app/src/**/*.cmake', recursive=True) + glob.glob(R + '/sdk/cmake/*.cmake')
OPT = re.compile(r'^\s*option\(\s*(\w+)\s+"(?:[^"\\]|\\.)*"\s+(\S+?)\s*\)', re.M)
D = {}
for f in F:
    for n, v in OPT.findall(open(f, encoding='utf-8', errors='replace').read()):
        D.setdefault(n, set()).add(v)
vrai = lambda v: {'ON': 'ON', 'TRUE': 'ON', '1': 'ON', 'YES': 'ON'}.get(v.upper(), 'OFF' if v.upper() in ('OFF', 'FALSE', '0', 'NO') else v)
for d in sys.argv[1:] or [R + '/app/out/pc', R + '/app/out/switch']:
    c = os.path.join(d, 'CMakeCache.txt')
    if not os.path.isfile(c): continue
    print('== ' + d)
    for n, v in re.findall(r'^(\w+):\w+=(.*)$', open(c, encoding='utf-8', errors='replace').read(), re.M):
        if n in D and vrai(v) not in {vrai(x) for x in D[n]}:
            print('  %s = %s, défaut %s' % (n, v, ' ou '.join(sorted(D[n]))))
