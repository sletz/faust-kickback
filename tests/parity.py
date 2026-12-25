#!/usr/bin/env python3
"""The port against the JSFX, sample by sample: dsp/kickback.dsp rendered by faustprobe, the JSFX by tests/render_jsfx.cpp.

  python3 tests/parity.py RENDER_JSFX KickBack.jsfx COPY.jsfx

The instruments without noise are compared with the original itself, the others with the copy of scripts/tap_jsfx.py, that has the noises of
the port. Each case has a bound in dB below the sound. The level of every instrument is also the one of the original.
"""
import os
import re
import subprocess
import sys
import tempfile
import threading
from concurrent.futures import ThreadPoolExecutor

import numpy as np

RENDER, ORIGINAL, COPY = sys.argv[1:]
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
PROBE = os.environ.get('FAUSTPROBE', 'faustprobe')
BOUND = -110
SOURCE = open(ORIGINAL, encoding='utf-8').read()

# The sliders of the JSFX, by the names of dsp/kickback.dsp. Its kits are in the other order
SLIDERS = {name: i + 1 for i, name in enumerate((
    'Kit', 'Pattern', 'Layer', 'Swing', 'Accent', 'Tune', 'Decay', 'Tone', 'Snappy', 'Velocity', 'Channel', 'Bass Level', 'Bass Tone', 'Bass Decay', 'Snare Level', 'Snare Tone',
    'Snare Snappy', 'Low Tom Level', 'Low Tom Tuning', 'Mid Tom Level', 'Mid Tom Tuning', 'High Tom Level', 'High Tom Tuning', 'Rim Level', 'Clap Level', 'Cowbell Level',
    'Cymbal Level', 'Cymbal Tone', 'Cymbal Decay', 'Open Hat Level', 'Open Hat Decay', 'Closed Hat Level', 'Volume', 'Gain'))}
RHYTHM, PERCUSSION = ('Kit', 'Swing', 'Accent', 'Tempo', 'Length', 'Division', 'Run', 'Position'), ('Tune', 'Decay', 'Tone', 'Snappy', 'Gain')

# What a MIDI note plays, for each kit; and the first note of each instrument
number = lambda name, size: {int(i): int(v) for i, v in re.findall(rf'\b{name}\[(\d+)\] = (-?\d+);', SOURCE) if int(i) < size}
MIDI = [number('MZGM', 128), {n: v for n, v in number('KGM', 128).items()}, {n - 128: v - 15 for n, v in number('KGM', 256).items() if n >= 128}]
NOTES = [{v: n for n, v in sorted(m.items(), reverse=True)} for m in MIDI]

LANES = {}
for p, lane, steps in re.findall(r'^kc_lane\((\d+), \d+, (\d+), "(.*)"\);', SOURCE, re.M):
    LANES.setdefault(int(p), {})[int(lane)] = steps
SIZES = {int(p): (int(n), int(s)) for p, n, s in re.findall(r'^PN\[(\d+)\] = (\d+); PS\[\d+\] = (\d+);', SOURCE, re.M)}


def path(name):
    group = 'Rhythm' if name in RHYTHM else 'Kits_78_and_66' if name in PERCUSSION else 'Kit_80'
    return f'{group}/{name}'.replace(' ', '_')


def steps(lanes):
    """The controls of a pattern: eight steps in a number, two bits for each."""
    for lane in range(15):
        text = lanes.get(lane, '').ljust(32, '.')
        for part in range(4):
            yield f'Steps/Lane_{lane + 1}/Lane_{lane + 1}_Part_{part + 1}={sum(".oxX".index(c) << 2 * i for i, c in enumerate(text[8 * part:8 * part + 8]))}'


def jsfx(path, hits, knobs, frames, rate, transport):
    out = os.path.join(TMP, f'j{threading.get_ident()}.f64')
    knobs = {'Sequencer': 1, **knobs, 'Kit': 2 - knobs.get('Kit', 0)}
    args = [f'slider={SLIDERS[k]}:{v}' for k, v in knobs.items() if k in SLIDERS] + [f'bpm={knobs.get("Tempo", 120)}']
    if transport:
        args.append(f'play={knobs.get("Tempo", 120)}:{transport[1]}@{transport[0]}')
    args += [f'{at}:153:{note}:{v}' for at, note, v in hits]
    subprocess.run([RENDER, path, out, str(rate), str(frames), *args], check=True)
    return np.fromfile(out).reshape(-1, 2)[:, 0]


def merged(p, q):
    """A pattern and the one over it, as the original plays them: one of twelve steps skips some of the sixteen of the other."""
    if q < 0:
        return LANES[p], SIZES[p]
    skip = [0 if SIZES[x][0] == 16 else 0x8888 if SIZES[x][1] == 3 else 0x330 for x in (p, q)]
    played, lanes = [c for c in range(16) if not (skip[0] | skip[1]) >> c & 1], {}
    for x, s in ((p, skip[0]), (q, skip[1])):
        for lane, text in LANES[x].items():
            new = ''.join(text[sum(1 for i in range(c) if not s >> i & 1)] for c in played)
            old = lanes.get(lane, '.' * len(new))
            lanes[lane] = ''.join(a if a != '.' else b for a, b in zip(new, old))
    return lanes, (len(played), min(SIZES[p][1], SIZES[q][1]))


def port(hits, knobs, frames, rate, transport):
    out = os.path.join(TMP, f'p{threading.get_ident()}.npy')
    knobs = dict(knobs)
    kit, velocity = knobs.get('Kit', 0), knobs.pop('Velocity', 0)
    pattern, layer = knobs.pop('Pattern', 1) - 1, knobs.pop('Layer', 0) - 1
    lanes, (knobs['Length'], knobs['Division']) = merged(pattern, layer)
    args = [a for k, v in knobs.items() for a in ('--set', f'{path(k)}={v}')] + [a for s in steps(lanes) for a in ('--set', s)]
    sign = {}
    for at, note, v in hits:               # a new number strikes the pad: the sign changes when the strength does not
        if note in MIDI[kit]:
            pad = MIDI[kit][note]
            strength = 1 if v >= (101 if kit == 0 else 126 if velocity else 100) else v / 127 if velocity and kit else .75
            sign[pad] = -sign.get(pad, -1)
            args += ['--at', f'{at}', f'Pads/Pad_{pad + 1}={sign[pad] * strength}']
    if transport:
        args += ['--set', f'{path("Position")}={transport[1]}', '--at', str(transport[0]), f'{path("Run")}=1']
    r = subprocess.run([PROBE, '--double', '-I', os.path.join(ROOT, 'dsp'), '--sr', str(rate), '-n', str(frames), '--in', 'zero', '--quiet', '--out', out, *args,
                        os.path.join(ROOT, 'dsp', 'kickback.dsp')], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError(r.stderr[:2000])
    return np.load(out)[:, 0]


def tempo(wanted, division, swing=0, rate=48000):
    """A tempo near this one, whose steps do not start on a sample: there, a rounding decides between this sample and the next."""
    while True:
        starts = [60 * rate / wanted / division * (k + swing * (k & 1)) % 1 for k in range(1, 40)]
        if all(.02 < x < .98 for x in starts):
            return round(wanted, 2)
        wanted += .01


NAMES = (('bass', 'snare', 'low tom', 'low conga', 'mid tom', 'mid conga', 'high tom', 'high conga', 'rim', 'claves', 'clap', 'maracas', 'cowbell', 'cymbal', 'open hat', 'closed hat'),
         ('bass', 'snare', 'rim', 'hat', 'cymbal', 'maracas', 'claves', 'high bongo', 'low bongo', 'conga', 'cowbell', 'tambourine', 'short guiro', 'long guiro', 'metal beat'),
         ('bass', 'snare', 'long snare', 'hat', 'cymbal', 'long cymbal', 'tambourine', 'cowbell', 'conga', 'high bongo', 'low bongo', 'claves', 'rim', 'guiro', 'quijada'))
YEARS = (80, 78, 66)
three = lambda k, v: [(.05, NOTES[k][v], 100 if k == 0 else 90), (.5, NOTES[k][v], 127), (.7, NOTES[k][v], 80)]     # normal, accent, and one before the end of the last
# name: which JSFX, hits (seconds, note, velocity), knobs, and the frame and the beat where the host starts
CASES = {}
for k in range(3):
    for v, name in enumerate(NAMES[k]):
        CASES[f'kit {YEARS[k]}, {name}'] = (COPY, three(k, v), {'Kit': k})
        CASES[f'level, kit {YEARS[k]}, {name}'] = (ORIGINAL, three(k, v), {'Kit': k})
for v in (0, 3, 5, 7, 8, 9):               # nothing sleeps in the middle of these, and they have no noise
    CASES[f'original, kit 80, {NAMES[0][v]}'] = (ORIGINAL, three(0, v), {})
LOW, HIGH = ({k: x for k in SLIDERS if SLIDERS[k] >= 12 and k != 'Gain' and 'Level' not in k and k != 'Volume'} for x in (0, 10))
ALL = [(.05 + .06 * i, NOTES[0][v], 127 if i % 3 else 90) for i, v in enumerate((0, 15, 1, 14, 2, 4, 6, 15, 3, 5, 7, 8, 9, 10, 11, 12, 13, 0, 14, 10, 8, 1, 15, 0))]
CASES |= {
    'kit 80, all of them, knobs at 0': (COPY, ALL, LOW),
    'kit 80, all of them, knobs at 10': (COPY, ALL, HIGH),
    'kit 80, all of them, 44100 Hz': (COPY, ALL, {'Accent': 10}),
    'kit 80, all of them, 96000 Hz': (COPY, ALL, {'Volume': 10, 'Snare Level': 2, 'Cymbal Level': 9}),
    **{f'kit {YEARS[k]}, all of them, {n}': (COPY, [(.05 + .08 * i, NOTES[k][i], 60 + 4 * i) for i in range(15)], {'Kit': k, **knobs}) for k in (1, 2) for n, knobs in (
        ('high and long', {'Tune': 7, 'Decay': .5, 'Tone': 100, 'Snappy': 100}), ('low and short', {'Tune': -9.5, 'Decay': -.8, 'Tone': 0, 'Snappy': 0, 'Gain': 100}),
        ('by velocity', {'Velocity': 1, 'Accent': 8}))},
    **{f'pattern {p + 1}, kit {YEARS[p % 3]}': (COPY, [], {'Kit': p % 3, 'Pattern': p + 1, 'Tempo': tempo(97 + 5 * p, SIZES[p][1])}, (.1, 0)) for p in range(29)},
    'patterns 1 and 18': (COPY, [], {'Pattern': 1, 'Layer': 18, 'Tempo': tempo(140, 3)}, (.1, 0)),
    'patterns 17 and 3': (COPY, [], {'Pattern': 17, 'Layer': 3, 'Tempo': tempo(140, 4)}, (.1, 0)),
    'patterns 17 and 18': (COPY, [], {'Pattern': 17, 'Layer': 18, 'Tempo': tempo(140, 3), 'Kit': 1}, (.1, 0)),
    'swing': (COPY, [], {'Pattern': 4, 'Swing': 33, 'Tempo': tempo(125, 4, .33)}, (.1, 0)),
    'swing does not touch triplets': (COPY, [], {'Pattern': 19, 'Swing': 33, 'Tempo': tempo(125, 3)}, (.1, 0)),
    'a host inside a step': (COPY, [], {'Pattern': 4, 'Tempo': 133}, (.1, 9.3)),
}


def case(item):
    name, (original, hits, knobs, *transport) = item
    rate = next((r for r in (44100, 96000) if str(r) in name), 48000)
    f = lambda t: int(t * rate) // 64 * 64
    hits, frames = [(f(t) + 7 * i % 64, n, v) for i, (t, n, v) in enumerate(hits)], f(2)
    transport = (f(transport[0][0]), transport[0][1]) if transport else None
    knobs = {'Pattern': 1, **knobs}
    x = jsfx(original, hits, knobs, frames, rate, transport)
    y = port(hits, knobs, frames, rate, transport)
    level = lambda a: np.sqrt(np.mean(a ** 2))
    if name.startswith('level'):
        db = 20 * np.log10(level(y) / level(x))
        return abs(db) < 1.5, -999, f'{name:36s} {db:+7.2f} dB'
    sound, db = level(x), 20 * np.log10(level(y - x) / (level(x) + 1e-30) + 1e-30)
    away = np.flatnonzero(np.abs(y - x) > 1e-4)
    if os.environ.get('SAVE'):
        np.save(os.path.join(os.environ['SAVE'], re.sub(r'\W+', '_', name) + '.npy'), np.stack([x, y]))
    return db < BOUND and sound > 1e-3, db, f'{name:36s} {db:7.1f} dB' + (f', first away at {away[0] / rate:.4f} s' if db > BOUND and len(away) else '')


def guarded(item):
    try:
        return case(item)
    except Exception as e:
        return False, 0, f'{item[0]}: {e}'


with tempfile.TemporaryDirectory() as TMP, ThreadPoolExecutor(int(os.environ.get('JOBS', 6))) as pool:
    chosen = os.environ.get('CASES', '')      # a part of the names of the cases to run
    results = list(pool.map(guarded, [c for c in CASES.items() if chosen in c[0]]))
for ok, _, line in results:
    print('ok  ' if ok else 'FAIL', line)
bad = sum(not ok for ok, _, _ in results)
print(f'{len(results)} cases, {bad} failed; the worst: {max(db for _, db, _ in results):.1f} dB')
sys.exit(bool(bad))
