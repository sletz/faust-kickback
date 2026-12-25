#!/usr/bin/env python3
"""The diagrams of the documentation of kickback.lib, docs/images/kickback-{model,bass,metal,voices,sequencer,library}.svg, in the
style of those of faust-acid. `make diagrams` writes them. The curves are the ones of the library, computed by faustprobe."""
import math
import os
import re
import subprocess
from html import escape
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / 'docs/images'
LIGHT = dict(page='#ffffff', edge='#d0d7de', ink='#24292f', quiet='#57606a', key='#a35200', box='#ffffff', line='#6e7781',
             b1='#fdf0e2', b2='#e2f3f0', b3='#e6eff9', b4='#f0ebf7', steel='#9aa5af', brass='#f08a55', felt='#c9b8a2', glow='#ffd998')
DARK = dict(page='#0d1117', edge='#30363d', ink='#e6edf3', quiet='#9da7b1', key='#ffb238', box='#161b22', line='#6e7681',
            b1='#33241a', b2='#12302c', b3='#172536', b4='#271f36', steel='#8c96a0', brass='#ff7a3d', felt='#8a7965', glow='#6b4a10')


def style():
    def colors(c):
        return f'''
    .page {{ fill: {c['page']}; stroke: {c['edge']} }}
    text {{ fill: {c['ink']} }}
    .quiet, .rate, .l, .f {{ fill: {c['quiet']} }}
    .k {{ fill: {c['key']} }}
    .b1 {{ fill: {c['b1']} }} .b2 {{ fill: {c['b2']} }} .b3 {{ fill: {c['b3']} }} .b4 {{ fill: {c['b4']} }}
    .box {{ fill: {c['box']}; stroke: {c['line']} }}
    .key {{ stroke: {c['ink']} }}
    .s, .w, .o {{ stroke: {c['ink']} }}
    .c, .cell {{ stroke: {c['key']} }}
    .thin {{ stroke: {c['quiet']} }}
    .is {{ fill: {c['ink']} }} .ic {{ fill: {c['key']} }}
    .steel {{ fill: {c['steel']}; stroke: {c['ink']} }} .brass {{ fill: {c['brass']}; stroke: {c['ink']} }}
    .felt {{ fill: {c['felt']}; stroke: {c['ink']} }} .ghost {{ stroke: {c['key']} }} .glow {{ fill: {c['glow']} }}
    .on {{ fill: #24292f; font-weight: bold }} .halo {{ stroke: {c['page']} }}'''
    return f'''  <style>
    text {{ font-size: 13px }}
    .bt {{ font-size: 16px; font-weight: bold }}
    .t {{ font-size: 14.5px; font-weight: bold }}
    .rate {{ font-style: italic }}
    .l {{ font-size: 12px }}
    .k, .f {{ font-family: Menlo, Consolas, monospace; font-size: 11.5px }}
    .k {{ font-weight: bold }}
    .box {{ stroke-width: 1.2 }}
    .halo {{ stroke-width: 4; paint-order: stroke }}
    .key {{ stroke-width: 2.2 }}
    .s {{ fill: none; stroke-width: 1.8 }}
    .w, .cell, .o {{ fill: none; stroke-width: 1.7; stroke-linejoin: round; stroke-linecap: round }}
    .o {{ stroke-width: 2.8 }}
    .c {{ fill: none; stroke-width: 1.6; stroke-dasharray: 5 4 }}
    .thin {{ fill: none; stroke-width: 1 }}
    .steel, .brass, .felt {{ stroke-width: 1.2 }}
    .ghost {{ fill: none; stroke-width: 1.4; stroke-dasharray: 5 4 }}{colors(LIGHT)}
    @media (prefers-color-scheme: dark) {{{colors(DARK)}
    }}
  </style>
  <defs>
    <marker id="s" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="9" markerHeight="9" markerUnits="userSpaceOnUse" orient="auto-start-reverse"><path d="M0 0 L10 5 L0 10 z" class="is"/></marker>
    <marker id="c" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="9" markerHeight="9" markerUnits="userSpaceOnUse" orient="auto-start-reverse"><path d="M0 0 L10 5 L0 10 z" class="ic"/></marker>
  </defs>'''


class Drawing:
    def __init__(self, height, title, desc):
        self.out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 {height}" font-family="Helvetica, Arial, sans-serif" '
                    'role="img" aria-labelledby="title desc">', f'  <title id="title">{title}</title>', f'  <desc id="desc">{desc}</desc>', style(),
                    f'  <rect x="0.5" y="0.5" width="999" height="{height - 1}" rx="12" class="page"/>']
        self.head, self.bands = len(self.out), []   # the bands are drawn first, under the arrows

    def add(self, s):
        self.out.append('  ' + s)

    def text(self, x, y, s, cls='', anchor='middle'):
        self.add(f'<text x="{x}" y="{y}" class="{cls}" text-anchor="{anchor}">{escape(s)}</text>')

    def band(self, y, h, n, title, rate=''):
        self.bands.append(f'  <rect x="10" y="{y}" width="980" height="{h}" rx="10" class="b{n}"/>')
        self.text(34, y + 24, title, 'bt', 'start')
        if rate:
            self.text(974, y + 24, rate, 'rate', 'end')

    def box(self, x, y, w, h, title, *lines, key=False):
        """A line is plain text, k:fields or f:names of the library."""
        self.add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" class="box{" key" if key else ""}"/>')
        at = y + h / 2 - (len(lines) * 17) / 2 + 5
        self.text(x + w / 2, at, title, 't')
        for i, line in enumerate(lines):
            m = re.match(r'([kf]):(.*)', line)
            self.text(x + w / 2, at + 18 + 17 * i, m[2] if m else line, m[1] if m else 'd')

    def path(self, d, cls, marker=''):
        self.add(f'<path d="{d}" class="{cls}"{marker}/>')

    def arrow(self, *points, kind='s', head=True):
        self.path('M' + ' L'.join(f'{x} {y}' for x, y in points), kind, f' marker-end="url(#{kind})"' if head else '')

    def dot(self, x, y, cls='is'):
        self.add(f'<circle cx="{x}" cy="{y}" r="3.2" class="{cls}"/>')

    def legend(self, y, *items):
        x = 34
        for kind, name, meaning in items:
            if kind in 'sc':
                self.arrow((x, y - 4), (x + 36, y - 4), kind=kind)
                x += 44
            else:
                self.text(x, y, name, kind, 'start')
                x += round(len(name) * 7 + 9)
            self.text(x, y, meaning, 'd', 'start')
            x += round(len(meaning) * 6.4 + 26)

    def save(self, name):
        (DOCS / name).write_text('\n'.join(self.out[:self.head] + self.bands + self.out[self.head:]) + '\n</svg>\n', encoding='utf-8')


def curves(frames, *expressions, every=1):
    """The values of expressions of the library, one list for each output."""
    command = [os.environ.get('FAUSTPROBE', 'faustprobe'), '--double', '-I', str(ROOT / 'dsp'), '--sr', '48000', '--in', 'zero', '-n', str(frames), '--every', str(every)]
    for e in expressions:
        command += ['--eval', e]
    done = subprocess.run(command + [str(ROOT / 'dsp/kickback.lib')], capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(done.stderr)
    rows = [[float(x) for x in line.split(',')[1:]] for line in done.stdout.splitlines() if re.match(r'\d+,', line)]
    return [list(c) for c in zip(*rows)]


def plot(points, x, y):
    return 'M' + ' L'.join(f'{x(a):.1f} {y(b):.1f}' for a, b in points)


def response(expressions, points=240, low=20, high=20000):
    """The level of filters in dB, and the frequencies."""
    command = [os.environ.get('FAUSTPROBE', 'faustprobe'), '--double', '-I', str(ROOT / 'dsp'), '--sr', '48000', '-n', '24000', '--freqresp', f'{points}:{low}:{high}']
    for e in expressions:
        command += ['--eval', e]
    done = subprocess.run(command + [str(ROOT / 'dsp/kickback.lib')], capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(done.stderr)
    rows = [[float(x) for x in line.split(',')] for line in done.stdout.splitlines() if re.match(r'\d+\.?\d*,', line)]
    return [r[0] for r in rows], [[r[1 + 2 * i] for r in rows] for i in range(len(expressions))]


def frame(d, x, y, w, h):
    d.add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="4" class="box"/>')


def wave(d, sound, x, y, w, h, cls='cell', top=None):
    """A sound as an envelope: the lowest and the highest sample of each column."""
    top = top or max(map(abs, sound)) or 1
    wide = max(1, round(len(sound) / w))
    d.add('<path d="' + ' '.join(f'M{x + t / len(sound) * w:.1f} {y + h / 2 - max(c) / top * h / 2:.1f} V{y + h / 2 - min(c) / top * h / 2 + .6:.1f}'
                                 for t in range(0, len(sound), wide) for c in [sound[t:t + wide]]) + f'" class="{cls}"/>')


def model():
    d = Drawing(836, 'The structure of the instrument of kickback.lib',
                'The sequencer reads its lanes, or somebody strikes the pads: both give a hit for each instrument of the chosen kit. In the kit 80 a hit becomes a pulse of a '
                'millisecond, that strikes resonators and opens amplifiers, through which pass six square oscillators that never stop, or some noise. In the two other kits a hit '
                'starts sines, square waves and envelopes.')
    d.band(10, 150, 1, 'Who strikes', 'sequencer.play')
    d.box(34, 46, 200, 98, 'Clock', 'counts the time of a step,', 'or follows a host', 'k:tempo, division, swing')
    d.box(282, 46, 220, 98, 'Lanes', 'as many as instruments,', 'up to 32 steps', 'k:level(lane, s), length', key=True)
    d.box(778, 46, 196, 98, 'Pads', 'MIDI notes, or a mouse')
    d.arrow((234, 95), (282, 95), kind='c')
    d.arrow((502, 95), (560, 95), (560, 186), (506, 186), (506, 200), kind='c')
    d.arrow((778, 95), (720, 95), (720, 186), (584, 186), (584, 200), kind='c')
    d.text(640, 100, 'a hit for each', 'd')
    d.text(640, 117, 'instrument', 'd')
    d.band(200, 380, 2, 'Kit 80: circuits', 'kit80.play')
    d.box(34, 246, 190, 76, 'Pulse', 'of a millisecond', 'f:_pulse, _edges')
    d.box(300, 246, 300, 76, 'Resonators', 'bass, snare, toms, congas, rim, claves', 'k:bassTone, bassDecay, tomTuning', key=True)
    d.arrow((224, 284), (300, 284), kind='c')
    d.box(34, 362, 190, 76, 'Six square waves', 'that never stop', 'f:_metals', key=True)
    d.box(300, 362, 130, 76, 'Band passes', '1 to 12 kHz')
    d.box(476, 362, 124, 76, 'Amplifiers', 'that saturate', 'f:_swing')
    d.arrow((224, 400), (300, 400))
    d.arrow((430, 400), (476, 400))
    d.text(614, 392, 'cowbell, cymbal,', 'd', 'start')
    d.text(614, 409, 'hats', 'd', 'start')
    d.box(34, 478, 190, 76, 'Noises', 'one for each instrument', 'k:noise(i)', key=True)
    d.box(300, 478, 130, 76, 'Filters', 'by instrument')
    d.box(476, 478, 124, 76, 'Amplifiers', 'opened by', 'an envelope')
    d.arrow((224, 516), (300, 516))
    d.arrow((430, 516), (476, 516))
    d.text(614, 500, 'clap, maracas,', 'd', 'start')
    d.text(614, 517, 'wires of the snare,', 'd', 'start')
    d.text(614, 534, 'skins of the toms', 'd', 'start')
    d.arrow((262, 284), (262, 342), (538, 342), (538, 362), kind='c')
    d.dot(262, 284, 'ic')
    d.arrow((262, 342), (262, 458), (538, 458), (538, 478), kind='c')
    d.dot(262, 342, 'ic')
    d.box(778, 246, 196, 76, 'Levels', 'one for each group', 'k:bassLevel, snareLevel...')
    d.arrow((600, 284), (778, 284))
    d.arrow((726, 400), (752, 400), (752, 300), (778, 300))
    d.arrow((744, 516), (764, 516), (764, 312), (778, 312))
    d.box(778, 362, 196, 76, 'High pass', '8 Hz: the capacitor', 'of the output')
    d.box(778, 478, 196, 76, 'Volume', 'k:volume')
    d.arrow((876, 322), (876, 362))
    d.arrow((876, 438), (876, 478))
    d.band(596, 176, 3, 'Kits 78 and 66: recipes', 'kit78.play, kit66.play')
    d.box(34, 638, 190, 98, 'Sines and squares', 'that start with the hit', 'k:tune', 'f:_ping, _buzz', key=True)
    d.box(272, 638, 190, 98, 'Noises, clicks', 'of a ratchet', 'k:noise(i)', 'f:_clicks', key=True)
    d.box(510, 638, 214, 98, 'Envelopes, filters', 'by instrument', 'k:decay, snappy', 'f:_dying')
    d.box(778, 638, 196, 98, 'Volume', 'k:volume')
    d.arrow((224, 687), (246, 687), (246, 622), (617, 622), (617, 638))
    d.arrow((462, 687), (510, 687))
    d.arrow((724, 687), (778, 687))
    d.text(34, 758, 'The chosen kit receives the hits; the sounds of the two others end by themselves.', 'd', 'start')
    d.legend(808, ('k', 'bassTone', 'field of a kit or of sequencer'), ('f', '_pulse', 'function of the library'), ('s', '', 'sound'), ('c', '', 'what moves it'))
    d.save('kickback-model.svg')


def bass():
    rate, frames = 48000, 24000
    hit = '(ba.time == 0)'
    push = f'((\\(e).(e + (_pulse{hit} - e) * (1 - ba.tau2pole(ba.if(_pulse{hit} > e, 0.0001, 0.0017)))) ~ _) : min(1))'
    p, edges, freq = curves(frames, f'_pulse{hit}', f'_edges(0.0004, _pulse{hit})', f'56 * (1 + 1.3 * {push}) * (1 + 0.045 * _fall(0.11, {hit}, 1))')
    sounds = curves(frames, *[f'kit80[bassDecay = {x};].bass({hit})' for x in (.1, .5, 1)])
    d = Drawing(640, 'How a pulse becomes a bass drum',
                'At the top the circuit: a pulse of a millisecond, its two edges, a resonator whose sound comes back to shorten it, and the tone. At the bottom left, the pulse, '
                'its edges and the pitch, that falls to 56 Hz. At the bottom right, the sound for three places of bassDecay.')
    d.band(10, 196, 2, 'The circuit', 'kit80.bass')
    d.box(34, 66, 130, 82, 'Pulse', '1 ms, as high', 'as the blow', 'f:_pulse')
    d.box(212, 66, 130, 82, 'Edges', 'the second one', 'is weaker', 'f:_edges')
    d.box(408, 66, 190, 82, 'Resonator', 'a filter that rings', 'k:bassDecay', key=True)
    d.box(664, 66, 130, 82, 'Curve', 'x + 0.1 x\u00b2')
    d.box(842, 66, 132, 82, 'Low pass', '471 to 6564 Hz', 'k:bassTone')
    for a, b in ((164, 212), (342, 408), (598, 664), (794, 842)):
        d.arrow((a, 107), (b, 107))
    d.arrow((99, 148), (99, 180), (460, 180), (460, 148), kind='c')
    d.text(280, 197, 'the pulse pushes the pitch up', 'd')
    d.arrow((630, 107), (630, 180), (546, 180), (546, 148), kind='c')
    d.dot(630, 107, 'ic')
    d.text(640, 186, 'a loud sound rings for a shorter time', 'd', 'start')
    d.band(222, 408, 1, 'What comes out')
    x, w, ms = 92, 340, 240
    X = lambda t: x + t / ms * w                       # 5 ms
    frame(d, x, 260, w, 126)
    d.text(x + 88, 246, 'The pulse and its two edges', 't', 'start')
    Y = lambda v: 340 - v * 58
    d.path(plot(list(enumerate(p[:ms])), X, Y), 'ghost')
    d.path(plot(list(enumerate(edges[:ms])), X, Y), 'o')
    for t in range(0, 6):
        d.text(round(X(t * 48), 1), 401, f'{t} ms' if t else '0', 'l')
    long = 1920                                        # 40 ms
    X2 = lambda t: x + t / long * w
    F = lambda f: 584 - math.log2(f / 50) / math.log2(3) * 122
    frame(d, x, 456, w, 134)
    d.text(x, 448, 'The pitch', 't', 'start')
    d.path(' '.join(f'M{x} {F(f):.1f} H{x + w}' for f in (56, 80, 112)), 'thin', ' opacity="0.4"')
    for f in (56, 80, 112):
        d.text(x - 6, round(F(f) + 4, 1), f'{f} Hz', 'l', 'end')
    d.path(plot([(t, freq[t]) for t in range(0, long, 12)], X2, F), 'cell')
    for t in range(0, 41, 10):
        d.text(round(X2(t * 48), 1), 606, f'{t} ms' if t else '0', 'l')
    top = max(max(map(abs, s)) for s in sounds)
    for i, (value, sound) in enumerate(zip((.1, .5, 1), sounds)):
        y = 260 + 114 * i
        frame(d, 520, y, 446, 102)
        d.text(958, y + 18, f'bassDecay = {value}', 'k', 'end')
        wave(d, sound, 522, y + 4, 442, 94, 'cell', top)
    d.text(520, 246, 'The sound', 't', 'start')
    for t in range(0, 6):
        d.text(520 + 442 * t / 5, 606, f'{t / 10:g} s' if t else '0', 'l')
    d.save('kickback-bass.svg')


def metal():
    freqs = (211.5, 315, 380.7, 538.4, 558.3, 823.6)
    frames = 480
    squares = curves(frames, *[f'_metal({i})' for i in range(6)], '_metals')
    d = Drawing(760, 'Six oscillators for the cowbell, the cymbal and the hats',
                'At the top left the six square waves and their sum. At the top right the band passes that take a part of it, for the cowbell, the cymbal and the hats. At the bottom, '
                'the sounds that come out, with three places of the decay for the cymbal and for the open hat.')
    d.text(34, 34, 'Six square waves that never stop', 'bt', 'start')
    d.text(300, 34, '10 ms of each one, and of their sum', 'd', 'start')
    for i, (f, s) in enumerate(zip(freqs, squares)):
        y = 52 + 34 * i
        if i > 3:
            d.bands.append(f'  <rect x="28" y="{y - 1}" width="454" height="31" rx="5" class="b4"/>')
        d.text(98, y + 19, f'{f:g} Hz', 'l', 'end')
        d.path(plot(list(enumerate(s)), lambda t: 108 + t / frames * 270, lambda v: y + 14 - v * 21), 'cell')
    d.text(388, 206, 'the cowbell', 'd', 'start')
    d.text(388, 223, 'has these two', 'd', 'start')
    d.text(98, 288, 'the sum', 't', 'end')
    d.path(plot(list(enumerate(squares[6])), lambda t: 108 + t / frames * 270, lambda v: 284 - v * 10), 's')
    d.text(388, 280, 'the cymbal and', 'd', 'start')
    d.text(388, 297, 'the hats have it', 'd', 'start')
    x, y, w, h = 556, 68, 410, 226
    d.text(x, 34, 'What each instrument takes', 'bt', 'start')
    d.text(x, 54, 'band passes, in dB', 'd', 'start')
    frame(d, x, y, w, h)
    X, Y = lambda f: x + math.log(f / 200) / math.log(100) * w, lambda v: y + (6 - v) / 46 * h
    d.path(' '.join(f'M{X(f):.1f} {y} v{h}' for f in (500, 1000, 2000, 5000, 10000)) + ' ' + ' '.join(f'M{x} {Y(v):.1f} h{w}' for v in (0, -20)), 'thin', ' opacity="0.35"')
    for f, name in ((200, '200'), (500, '500'), (1000, '1 kHz'), (2000, '2 kHz'), (5000, '5 kHz'), (10000, '10 kHz')):
        d.text(round(X(f), 1), y + h + 15, name, 'l')
    for v in (0, -20):
        d.text(x - 5, round(Y(v) + 4, 1), str(v).replace('-', '\u2212'), 'l', 'end')
    takes = (('cowbell', '_bandpass(1064, 4.225)', 'o'), ('cymbal, body', '_bandpass(7800, 2.156)', 'cell'), ('cymbal, shine', '_bandpass(9955, 0.8868)', 'ghost'), ('hats', '_bandpass(11940, 1.062)', 's'))
    f, levels = response([e for _, e, _ in takes], low=200)
    for (name, _, cls), level in zip(takes, levels):
        d.path(plot([(a, b) for a, b in zip(f, level) if -40 <= b], X, Y), cls)
    for i, (name, _, cls) in enumerate(takes):
        d.path(f'M{x + 12} {y + 18 + 18 * i} h26', cls)
        d.text(x + 45, y + 22 + 18 * i, name, 'l', 'start')
    d.bands.append('  <rect x="10" y="326" width="980" height="424" rx="10" class="b3"/>')
    d.text(34, 354, 'What comes out', 'bt', 'start')
    d.text(176, 354, 'a second of each one. The envelopes start with the pulse, the oscillators do not: no two blows are the same', 'd', 'start')
    hit = '(ba.time == 0)'
    cells = [('cowbell', '', f'kit80.cowbell{hit}'), ('closed hat', '', f'kit80.hat({hit}, 0)'), ('a closed hat stops the open one', '', f'kit80[openDecay = 1;].hat(ba.time == 14400, {hit})')]
    cells += [('open hat', f'openDecay = {v}', f'kit80[openDecay = {v};].hat(0, {hit})') for v in (0, .4, 1)]
    cells += [('cymbal', f'cymbalDecay = {v}', f'kit80[cymbalDecay = {v};].cymbal{hit}') for v in (0, .5, 1)]
    sounds = curves(48000, *[c[2] for c in cells])
    for i, ((name, knob, _), sound) in enumerate(zip(cells, sounds)):
        cx, cy = 34 + 318 * (i % 3), 368 + 124 * (i // 3)
        frame(d, cx, cy, 304, 110)
        wave(d, sound, cx + 4, cy + 26, 296, 80)
        d.text(cx + 10, cy + 18, name, 't', 'start')
        d.text(cx + 294, cy + 18, knob, 'k', 'end')
    d.save('kickback-metal.svg')


def voices():
    d = Drawing(890, 'The fifteen instruments of the two kits, what they are made of and how long they sound',
                'For each instrument of the kits 78 and 66: its sound during a third of a second, what makes it, and the time after which it is 40 dB lower.')
    kits = (('kit78', 'Kit 78', (('bass', '62.5 Hz, falls'), ('snare', '340 Hz, noise'), ('rim', '1480 Hz'), ('hat', 'noise'), ('cymbal', 'noise'), ('maracas', 'noise'), ('claves', '2630 Hz'),
                ('highBongo', '600 Hz, falls'), ('lowBongo', '400 Hz, falls'), ('conga', '208 Hz, falls'), ('cowbell', 'two squares'), ('tambourine', 'noise, trembles'), ('shortGuiro', 'ratchet'),
                ('longGuiro', 'ratchet'), ('metalBeat', 'three squares'))),
            ('kit66', 'Kit 66', (('bass', '65 Hz'), ('snare', 'noise'), ('longSnare', 'noise'), ('hat', 'noise'), ('cymbal', 'noise'), ('longCymbal', 'noise'), ('tambourine', 'noise, trembles'),
                ('cowbell', '860, 4600 Hz'), ('conga', '195, 390 Hz'), ('highBongo', '600 Hz'), ('lowBongo', '400 Hz'), ('claves', '2200 Hz'), ('rim', '860 Hz'), ('guiro', 'ratchet'),
                ('quijada', 'ratchet, slows'))))
    shown, frames = 16000, 96000
    for k, (kit, title, instruments) in enumerate(kits):
        y0 = 10 + 424 * k
        d.band(y0, 412, 3 if k else 1, title, 'a third of a second')
        sounds = curves(frames, *[f'{kit}.{name}(ba.time == 0)' for name, _ in instruments])
        for i, ((name, made), sound) in enumerate(zip(instruments, sounds)):
            x, y = 34 + 190 * (i % 5), y0 + 38 + 122 * (i // 5)
            top = max(map(abs, sound))
            end = max(t for t, v in enumerate(sound) if abs(v) > top / 100) / 48000
            frame(d, x, y, 180, 114)
            d.text(x + 8, y + 18, name, 'k', 'start')
            d.text(x + 172, y + 18, f'{end:.2f} s' if end >= .095 else f'{1000 * end:.0f} ms', 'l', 'end')
            wave(d, sound[:shown], x + 4, y + 26, 172, 64)
            d.text(x + 8, y + 106, made, 'l', 'start')
    d.text(34, 874, 'A frequency is a sine that decays. At the right of the name, the time after which the sound is 40 dB lower, for decay = 0 and tune = 0.', 'd', 'start')
    d.save('kickback-voices.svg')


def sequencer():
    lanes = (('bass', '7000000050700000'), ('snare', '0000700020007002'), ('hat', '7252725272527252'))
    pick = lambda text: '(' + ', '.join(str(int(c) / 7) for c in text) + ') : ba.selectn(16, s % 16)'
    rhythm = ' '.join(f'level({i}, s) = {pick(text)};' for i, (_, text) in enumerate(lanes))
    step, d = 6000, Drawing(520, 'Sixteen steps of three lanes, and what the swing does',
                            'At the top the lanes: a bar for each step that plays, as high as its blow is strong. At the bottom the hits that the sequencer gives for the third lane, '
                            'without swing and with a swing of a third of a step: one step out of two is late.')
    plain, swung = (curves(16 * step, f'sequencer[tempo = 120; {more} {rhythm}].play(3, 1, 0)') for more in ('', 'swing = 1.0 / 3;'))
    x0, x1 = 130, 966
    w = (x1 - x0) / 16
    X = lambda t: x0 + t / step * w
    d.text(34, 34, 'Sixteen steps', 'bt', 'start')
    d.text(154, 34, 'division = 4: four in a beat', 'd', 'start')
    for s in range(16):
        d.bands.append(f'  <rect x="{x0 + s * w:.1f}" y="52" width="{w - 3:.1f}" height="248" rx="5" class="b{1 if s % 4 else 4}"/>')
        d.text(round(x0 + (s + .5) * w - 1.5, 1), 70, str(s), 'k')
    d.text(34, 70, 's', 'k', 'start')
    for i, (name, text) in enumerate(lanes):
        y = 80 + 72 * i
        d.text(34, y + 34, name, 't', 'start')
        d.text(34, y + 52, f'level({i}, s)', 'k', 'start')
        d.path(f'M{x0} {y + 64} H{x1 - 3}', 'thin', ' opacity="0.5"')
        for s, c in enumerate(text):
            if c != '0':
                high = int(c) / 7 * 58
                d.add(f'<rect x="{x0 + s * w + 6:.1f}" y="{y + 64 - high:.1f}" width="{w - 15:.1f}" height="{high:.1f}" rx="3" class="{"brass" if c == "7" else "ic"}"/>')
    d.text(34, 334, 'The hits of the hat', 'bt', 'start')
    d.text(196, 334, 'a step out of two is late by a part of a step; the two together keep their length', 'd', 'start')
    d.path(' '.join(f'M{X(s * step):.1f} 350 V478' for s in range(17)), 'thin', ' opacity="0.3"')
    for y, name, hits in ((408, 'swing = 0', plain[2]), (472, 'swing = 0.33', swung[2])):
        d.text(34, y - 14, name, 'k', 'start')
        d.path(f'M{x0} {y} H{x1}', 'thin', ' opacity="0.6"')
        for t, v in enumerate(hits):
            if v:
                d.path(f'M{X(t) + 1.2:.1f} {y} V{y - 46 * v:.1f}', 'o')
    a, b = X(step), X(step * 4 / 3)
    d.path(f'M{a:.1f} 486 H{b + 1:.1f}', 'cell')
    d.text(round((a + b) / 2, 1), 502, 'late', 'l')
    d.text(x1, 502, '60 / (tempo * division) seconds for each step', 'l', 'end')
    d.save('kickback-sequencer.svg')


def library():
    d = Drawing(540, 'The functions and the files of kickback.lib',
                'The page and the plugin run kickback.dsp, the three kits with their sequencer. kit80.dsp is the first kit for a MIDI keyboard. They call the four environments of the '
                'library, that are made of the same envelopes, filters and oscillators.')
    d.band(10, 176, 1, 'Programs')
    d.box(34, 46, 220, 50, 'Web page', 'f:web/kick-engine.js', key=True)
    d.box(302, 46, 220, 50, 'Plugin', 'f:plugin/KickHost.h', key=True)
    d.box(754, 46, 220, 50, 'Your own', 'one drum, another rhythm ...')
    d.box(134, 126, 288, 50, 'kickback.dsp', 'the three kits and their sequencer')
    d.box(484, 126, 220, 50, 'kit80.dsp', 'for MIDI pads')
    d.arrow((194, 96), (194, 126))
    d.arrow((362, 96), (362, 126))
    d.band(214, 94, 2, 'Entry points', 'environments')
    for x, name, line in ((34, 'sequencer', 'play, step'), (282, 'kit80', 'play, bass, snare, tom ...'), (530, 'kit78', 'play, bass, claves ...'), (778, 'kit66', 'play, bass, quijada ...')):
        d.box(x, 246, 196, 50, name, line, key=True)
    d.arrow((154, 176), (154, 246))
    d.arrow((330, 176), (330, 246))
    d.arrow((390, 176), (390, 200), (610, 200), (610, 246))
    d.arrow((610, 200), (832, 200), (832, 246))
    d.dot(610, 200)
    d.arrow((594, 176), (594, 188), (430, 188), (430, 246))
    d.arrow((876, 96), (876, 246))
    d.band(336, 160, 3, 'Parts')
    d.box(34, 372, 196, 104, 'The clock', 'f:_clock')
    d.box(282, 372, 196, 104, 'The circuits', 'f:_pulse, _edges, _envelope', 'f:_swing, _soft, _metals', 'f:_glide')
    d.box(530, 372, 196, 104, 'The hits, the filters', 'f:_strength, _count, _fall', 'f:_bandpass, _ringing')
    d.box(778, 372, 196, 104, 'The sounds that decay', 'f:_ping, _buzz, _dying', 'f:_clicks, _jingle')
    d.arrow((132, 296), (132, 372))
    d.arrow((380, 296), (380, 372))
    d.arrow((436, 296), (436, 322), (580, 322), (580, 372))
    d.arrow((628, 296), (628, 372))
    d.arrow((690, 296), (690, 322), (830, 322), (830, 372))
    d.arrow((904, 296), (904, 372))
    d.arrow((854, 296), (854, 346), (676, 346), (676, 372))
    d.legend(524, ('s', '', 'calls'))
    d.save('kickback-library.svg')


DOCS.mkdir(parents=True, exist_ok=True)
for draw in (model, bass, metal, voices, sequencer, library):
    draw()
