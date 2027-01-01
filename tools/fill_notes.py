#!/usr/bin/env python3
"""opdarkness (2026-12-31): the machine copies' bulk fills told to the guard.

    python tools/fill_notes.py [--gen app/generated]

tools/batch9/z.py (idea 2020) makes a copy's fill loop one REX_BULK_FILL / REX_BULK_FILL_WORDS. The loop's stores recorded what they replaced
(BANJO_HOT_STORE_*: s.Note); the one call did not. The guard (banjo_cpu_verify, banjo_hot_guard_*) then ran the copy's logged form, could not put the
filled bytes back, and the call for real began on memory already cleared: Operation Darkness's 8232AFA8 frees each object of a memory pool and clears
the pool; with the guard on, the real call read the objects' tables from cleared memory and stopped the game at its start ("Call to invalid or
unregistered function at guest address 0x00000000"). Here 164 fills in 142 copies.

In each copy's running form (f_*): `REX_BULK_FILL*(ea, bytes, pattern);` -> `if (s.Note((u32)(ea), (u32)(bytes))) REX_BULK_FILL*(...);`, as a dcbz has it.
Fast::Note is the constant true: what a copy does outside the guard, and all of the Switch's code, does not change. Last of post_codegen.py's steps:
no step above sees the new form. The copies are made again at each generation; a second run changes nothing."""
import argparse
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CALL = re.compile(r'(?<!if \(s\.Note\()\bREX_BULK_FILL(?:_WORDS)?\(')
HEAD = re.compile(r'\b([fo])_sub_[0-9A-Fa-f]+\(PPCContext\b.*\{\s*$')


def arguments(text, at):
    """The macro's arguments from the character behind its '(' on, and the place behind its ')'."""
    depth, begin, out = 1, at, []
    for i in range(at, len(text)):
        c = text[i]
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
            if depth == 0:
                return out + [text[begin:i].strip()], i + 1
        elif c == ',' and depth == 1:
            out.append(text[begin:i].strip())
            begin = i + 1
    raise SystemExit('fill_notes: no end of a REX_BULK_FILL in: ' + text.strip())


def line(text):
    out, at, n = '', 0, 0
    for m in CALL.finditer(text):
        args, end = arguments(text, m.end())
        if len(args) != 3 or text[end:end + 1] != ';':
            raise SystemExit('fill_notes: a REX_BULK_FILL in a form this tool does not know: ' + text.strip())
        note = 'if (s.Note((u32)(%s), (u32)(%s))) ' % (args[0], args[1])
        if out.endswith(note) or text[at:m.start()].endswith(note):
            continue
        out += text[at:m.start()] + note
        at, n = m.start(), n + 1
    return out + text[at:], n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--gen', default=os.path.join(ROOT, 'app', 'generated'))
    a = ap.parse_args()
    fills = files = 0
    for path in sorted(glob.glob(os.path.join(a.gen, 'hot', 'n_*.h'))):
        with open(path, encoding='utf-8', newline='') as f:
            old = f.read()
        if 'REX_BULK_FILL' not in old:
            continue
        form, new, n = None, [], 0
        for l in old.split('\n'):
            m = HEAD.search(l)
            if m:
                form = m.group(1)
            if 'REX_BULK_FILL' in l:
                if form != 'f':
                    raise SystemExit('fill_notes: %s: a fill outside a running form: %s' % (os.path.basename(path), l.strip()))
                l, k = line(l)
                n += k
            new.append(l)
        if n:
            with open(path, 'w', encoding='utf-8', newline='') as f:
                f.write('\n'.join(new))
            fills, files = fills + n, files + 1
    print('fill_notes: %d fills told to the guard in %d copies' % (fills, files))
    return 0


if __name__ == '__main__':
    sys.exit(main())
