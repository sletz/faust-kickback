#!/usr/bin/env python3
"""Writes a copy of Kick Back whose instruments never sleep, and that has the noises of the port.

  python3 scripts/tap_jsfx.py KickBack.jsfx OUT.jsfx

What the copy changes:
- the original stops an instrument that is almost silent and empties its filters, so that the next hit finds them empty: in the copy, as in the
  machine, the six square oscillators and the noises never stop, and their filters neither. An instrument of the kits 78 and 66 is not cut
  either after twice its time, at -40 dB;
- the original has one noise, and the numbers that an instrument takes depend on the others that sound. In the copy each instrument has its own,
  the ones of `no.noises(6, i)`;
- the numbers in single precision that the original simulates, in its square oscillators, are in double precision.

It fails when a line that it changes is not found.
"""
import sys

source, copy = sys.argv[1:]
text = open(source, encoding='utf-8').read()


def replace(a, b, times=1):
    global text
    assert text.count(a) == times, f'{text.count(a)} times: {a}'
    text = text.replace(a, b)


# No simulated rounding
for name in ('f32', 'f32k'):
    replace(f'function {name}(x) local(c) ( c = x * 536870913; c - (c - x); );', f'function {name}(x) ( x; );')

# The noises: six steps of the generator of noises.lib at each sample, in whole numbers of 32 bits
replace('function mz_white() ( (((this.mz_uniform() * 2) - 1) * (1.7320508)); );', '''function nw_next(s) local(h, l) (
  s += 12345; s >= 4294967296 ? s -= 4294967296;
  h = floor(s / 65536); l = s - h * 65536;
  h = 1103515245 * h; h -= floor(h / 65536) * 65536;
  s = h * 65536 + 1103515245 * l;
  s - floor(s / 4294967296) * 4294967296;
);
function nw_tick() local(i) global(NW, nw_s) (
  i = 6;
  loop(6, i -= 1; nw_s = nw_next(nw_s); NW[i] = (nw_s >= 2147483648 ? nw_s - 4294967296 : nw_s) / 2147483647;);
);
function nw_white(i) global(NW) ( NW[i] * sqrt(3); );''')
replace('KMV = alloc(30 * 64);', '''KMV = alloc(30 * 64);
NW = alloc(6); KNOI = alloc(30); nw_s = 0;
KNOI[1] = 0; KNOI[3] = 1; KNOI[4] = 2; KNOI[5] = 3; KNOI[11] = 4; KNOI[16] = 0; KNOI[17] = 1; KNOI[18] = 2; KNOI[19] = 3; KNOI[20] = 4; KNOI[21] = 5;''')
replace('this.nhp.svf_proc(mzr.mz_white());', 'this.nhp.svf_proc(nw_white(0));')
replace('''  r = f32k(kmr.jr_next()) / 4294967296;
  r > KM_FMAX ? r = KM_FMAX;
  (r * 2) - 1;''', '  NW[KNOI[km_id]];')
replace('function km_noise() local(r) (', 'function km_noise() (')
replace('km_gl = km_gcur;', 'nw_tick();\nkm_gl = km_gcur;')

# Nothing sleeps
replace('memset(MZAW, 0, 10);', 'memset(MZAW, 1, 10);', 2)
replace('(segn & 31) == 0 ? (', '0 ? (')
replace('  !conga ? (\n    w = mzr.mz_white();', '  (\n    w = nw_white(sz + 1);')
replace('    shell = ((this.nlp.op_lp(pink, nlpc) * this.nenv.en_proc(p)) * (0.02919));', '    shell = ((this.nlp.op_lp(pink, nlpc) * this.nenv.en_proc(p)) * (0.02919)) * !conga;')
replace('  w = mzr.mz_white();\n  maracas ? (', '  w = nw_white(4);\n  this.bp.svf_proc(w); this.tbp.svf_proc(w); this.mhp.svf_proc(w);\n  maracas ? (')
for line in ('    this.mhp.svf_proc(w);\n    this.bp.svf_proc(0);\n', '    this.bp.svf_proc(w);\n    this.mhp.svf_proc(0);\n    this.tbp.svf_proc(w);\n'):
    replace(line, '')
replace('  v[6] > km_life * 2 + 0.005 ? v[0] = 0;\n', '')
replace('  memset(v, 0, 64);\n  v[16]', '  memset(v, 0, 16);\n  v[16]')
replace('      v[0] ? (\n        kv', '      v[0] ? (\n        km_id = id;\n        kv')
replace('km_acc = (accent / 10);\n', 'km_acc = (accent / 10);\nkm_awake ? 0 : ( km_awake = 1; u_i = 0; loop(30, km_trigger(u_i, 0); KMV[u_i * 64 + 6] = 1000000000; u_i += 1;); );\n')

open(copy, 'w', encoding='utf-8').write(text)
