#!/usr/bin/env python3
"""opdarkness: REX_PICK (tools/batch9/rn.py) through idea 5461 (tools/batch9/cb.py). A constant 0 must reach the assembler as xzr, and a 32-bit value must
keep its cast (csel reads 64 bits); the cards' macros still lose theirs. With an AArch64 g++ (RENUT_AARCH64_GXX, or aarch64-none-elf-g++ /
aarch64-linux-gnu-g++ in PATH or in /opt/devkitpro) the macro is assembled too, and the code of a 32-bit value looked at.
Run: python tools/tests/rex_pick_test.py"""
import importlib.util
import os
import re
import shutil
import subprocess
import sys
import tempfile

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
sys.path[:0] = [TOOLS, os.path.join(TOOLS, 'batch9')]


def rules(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(TOOLS, 'batch9', name + '.py'))
    m = importlib.util.module_from_spec(spec)
    m.IDEAS, m.HOT, m.EVERY = {}, lambda root: [], lambda root: []
    spec.loader.exec_module(m)
    return m


rn, cb = rules('rn'), rules('cb')
fails = 0


def check(what, ok):
    global fails
    if not ok:
        fails += 1
        print('FAIL:', what)


CARD = '#define REX_CARD_X(a, b) __asm__ volatile("lsr w16, %w0, #12\\n\\tlsr w17, %w1, #12" : : "r"((uint64_t)(a)), "r"((uint64_t)(b)) : "x16", "x17")\n'
with tempfile.TemporaryDirectory() as d:
    p = rn.PCH(d)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    os.makedirs(os.path.join(d, 'hot'), exist_ok=True)
    with open(p, 'w') as f:
        f.write('#pragma once\n#include <stdint.h>\n' + CARD)
    rn.pick_macro(d)
    cb.i5461_card_address_in_its_own_width(d)
    with open(p) as f:
        t = f.read()
    line = next(l for l in t.split('\n') if l.startswith('#define REX_PICK(') and '__asm__' in l)
    check('the cast of the picked value stays', '"r"((uint64_t)(a))' in line)
    check('a constant 0 is printed as a register', '%x4' in line)
    check('the cards lose theirs', '"r"((a)), "r"((b))' in t)
    gxx = os.environ.get('RENUT_AARCH64_GXX') or next((g for g in (shutil.which('aarch64-none-elf-g++'), shutil.which('aarch64-linux-gnu-g++'),
                                                      '/opt/devkitpro/devkitA64/bin/aarch64-none-elf-g++') if g and os.path.exists(g)), None)
    if gxx:
        src = os.path.join(d, 't.cpp')
        with open(src, 'w') as f:
            f.write('#include "%s"\nuint64_t zero(uint32_t x, uint64_t a) { return REX_PICK(ne, !=, x, 0, a, 0); }\n'
                    'uint64_t low(uint32_t x, uint64_t a, uint64_t b) { return REX_PICK(eq, ==, x, 0, (uint32_t)a, b); }\n' % p)
        r = subprocess.run([gxx, '-O2', '-std=gnu++20', '-c', src, '-o', os.path.join(d, 't.o')], capture_output=True, text=True)
        check('it assembles: ' + r.stderr[-300:], r.returncode == 0)
        s = subprocess.run([gxx, '-O2', '-std=gnu++20', '-S', src, '-o', '-'], capture_output=True, text=True).stdout
        low = s[s.find('_Z3lowjmm:'):]
        check('a 32-bit value is extended before the csel', re.search(r'(mov|uxtw|and|ubfx)\s+[wx]\d+, (w1\b|x1, 4294967295|x1, 0, 32)', low[:low.find('csel')]) is not None)
print('rex_pick_test: %s%s' % ('ok' if not fails else '%d failed' % fails, '' if gxx else ' (no AArch64 g++: text only)'))
sys.exit(1 if fails else 0)
