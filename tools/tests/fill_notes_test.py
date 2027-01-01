#!/usr/bin/env python3
"""opdarkness: tools/fill_notes.py. The copies' bulk fills tell the guard what they replace; a second run changes nothing; the original statements and an
unknown form are refused; and the logged form's write log puts a noted fill back (the C++ of banjo_hot_common.h's rule, in small).
Run: python tools/tests/fill_notes_test.py"""
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TOOL = os.path.join(ROOT, 'tools', 'fill_notes.py')
F = 'template <class S>\nstatic void f_sub_82000000(PPCContext& ctx, uint8_t* base, S& s) {\n'
O = 'static void o_sub_82000000(PPCContext& ctx, uint8_t* base, Logged& s) {\n'
WORDS = '\trex_bn1 = uint64_t(uint32_t(ctr.u32 - 1u)) + 1u; REX_BULK_FILL_WORDS(l_r6.u32, uint64_t(16) * rex_bn1, RexBulkPattern32(l_r4.u32));\n'
BYTES = '\tREX_BULK_FILL((r11.u32 + 4), uint64_t(1) * rex_bn1, RexBulkPattern8(ctx.r4.u8));\n'
fails = 0


def check(what, ok):
    global fails
    if not ok:
        fails += 1
        print('FAIL:', what)


def run(text):
    with tempfile.TemporaryDirectory() as d:
        os.mkdir(os.path.join(d, 'hot'))
        p = os.path.join(d, 'hot', 'n_82000000.h')
        with open(p, 'w', newline='') as f:
            f.write(text)
        r = subprocess.run([sys.executable, TOOL, '--gen', d], capture_output=True, text=True)
        with open(p, newline='') as f:
            return r.returncode, f.read(), r.stdout + r.stderr


code, once, said = run(F + WORDS + BYTES + '}\n' + O + '\tBANJO_HOT_STORE_U32(ea, 0);\n}\n')
check('it runs', code == 0 and '2 fills' in said)
check('words', 'if (s.Note((u32)(l_r6.u32), (u32)(uint64_t(16) * rex_bn1))) REX_BULK_FILL_WORDS(l_r6.u32, uint64_t(16) * rex_bn1, RexBulkPattern32(l_r4.u32));' in once)
check('bytes', 'if (s.Note((u32)((r11.u32 + 4)), (u32)(uint64_t(1) * rex_bn1))) REX_BULK_FILL((r11.u32 + 4), uint64_t(1) * rex_bn1, RexBulkPattern8(ctx.r4.u8));' in once)
code, twice, said = run(once)
check('a second run changes nothing', code == 0 and twice == once and '0 fills' in said)
crlf = (F + WORDS + '}\n').replace('\n', '\r\n')
check('line ends are kept', run(crlf)[1].count('\r\n') == crlf.count('\r\n'))
check('a fill in the original statements is refused', run(O + BYTES + '}\n')[0] != 0)
check('an unknown form is refused', run(F + '\tREX_BULK_FILL(ea, 4);\n}\n')[0] != 0)
text = open(os.path.join(ROOT, 'tools', 'post_codegen.py'), encoding='utf-8').read()
check('post_codegen.py runs it behind batch 9', text.rfind("tool('fill_notes.py')") > text.rfind("tool('codegen_batch9.py')") > 0)
print('fill_notes_test: %s' % ('ok' if not fails else '%d failed' % fails))
sys.exit(1 if fails else 0)
