# Faust Kickback

Three analog rhythm machines and their sequencer, computed from models of their circuits, as a Faust library, a plugin and a web page.
A pulse of a millisecond strikes resonators; six square waves that never stop are the metal of the cymbal, of the cowbell and of the
hats; the rest is filtered noise. No recording is played.

This is the Faust port of [Kick Back](https://github.com/chmaha/DSP-Ports-JSFX), the JSFX version by chmaha of
[Mz808](https://github.com/simozzer/Mz808) by Simon Moscrop and of the drum machine of
[KoniSynth](https://github.com/k0n1m4k1/KoniSynth) by k0n1m4k1. All the signal processing is Faust, and the sequencer too.

Based on KoniSynth by @k0n1m4k1 - https://github.com/k0n1m4k1/KoniSynth

**[Try it in the browser](https://sletz.github.io/faust-kickback/)** ·
**[Documentation of the library, with its diagrams](docs/kickback.md)** ·
**[Plugins for macOS and Windows](https://github.com/sletz/faust-kickback/releases)**

![The web page while the demo plays: the sixteen instruments of the kit 80, their knobs, and the steps of a rhythm](docs/images/web.jpg)

*The web page: over the steps, the level of the sound that each of them made.*

![The plugin: the same instruments, and the same rhythms](docs/images/plugin.jpg)

*The plugin (iPlug2).*

## What is in it

| | |
| --- | --- |
| [`dsp/kickback.lib`](dsp/kickback.lib) | the library, prefix `kb`: the three kits, the sequencer |
| [`dsp/kickback.dsp`](dsp/kickback.dsp) | the three kits and their sequencer in one program: what the page and the plugin run |
| [`dsp/kit80.dsp`](dsp/kit80.dsp) | the first kit alone, for the architectures of Faust that have MIDI pads |
| [`plugin/`](plugin) | the iPlug2 plugin: standalone, VST3, CLAP, Audio Unit |
| [`web/`](web) | the page and its AudioWorklet |

**The kit 80** has sixteen instruments, each one a model of its circuit. The bass drum is a resonator at 56 Hz: the pulse pushes its
pitch up, and a loud sound rings for a shorter time. The snare drum is two resonators and a noise. A closed hat stops the open one, that
shares its circuit.

**The kits 78 and 66** have fifteen instruments each, from two older machines: sines, square waves, noises and ratchets that decay.

**The sequencer** has 29 rhythms, and eight more that are empty. Any of them can be changed, and two can play together.

![The stages of the instrument, from the steps to the output](docs/images/kickback-model.svg)

The [documentation of the library](docs/kickback.md) also shows how a pulse becomes a bass drum, what the six square waves give, the
thirty instruments of the two other kits, and what the swing does.

## Controls

| | |
| --- | --- |
| Kit | 80, 78 or 66 |
| Level, Tone, Tuning, Decay, Snappy | of the instruments of the kit 80 |
| Tune, Decay, Tone, Snappy | of the kits 78 and 66, for all their instruments |
| Rhythm, With | the rhythm, and another one that plays at the same time |
| Steps | 16, 32, or 12, that are three or four in a beat |
| Clear, Restore | an empty rhythm, or the one of the beginning |
| Tempo, Swing, Accent | the swing delays one step out of two, by up to half a step |
| Velocity | in the kits 78 and 66, the velocity of a MIDI note is its level |

In the grid, a click writes a blow, a second one makes it an accent, a third one makes it soft, and a fourth one takes it away; a drag
paints the same thing on the other steps. The plugin follows the transport and the tempo of its host.

The notes are those of the drums of General MIDI. A program change chooses the rhythm. The controllers are the ones of Mz808:

| Controller | |
| --- | --- |
| 15 to 17 | the level, the tone and the decay of the bass drum |
| 18 to 20 | the level, the tone and the wires of the snare drum |
| 21 to 26 | the level and the tuning of the low, the mid and the high tom |
| 27, 28, 29 | the levels of the rim, of the clap and of the cowbell |
| 30, 31, 102 | the level, the tone and the decay of the cymbal |
| 103, 104, 105 | the level and the decay of the open hat, the level of the closed one |
| 14, 7 | the accent, the volume |

The page keeps the rhythms in the browser, and the plugin in the project of the host.

## The library

```faust
kb = library("kickback.lib");
ba = library("basics.lib");

// Bass, snare and closed hat
rhythm = kb.sequencer[
  tempo = 100;
  swing = 0.2;
  level(0, s) = (1, 0, 0, 0, 0, 0, 0.7, 0) : ba.selectn(8, s % 8);
  level(1, s) = s % 8 == 4;
  level(2, s) = 0.7;
];
kit = kb.kit80[bassDecay = hslider("decay", 0.9, 0, 1, 0.01);];
process = rhythm.play(3, checkbox("run"), 0) : \(b, s, h).(kit.bass(b) + kit.snare(s) + kit.hat(h, 0)) : *(0.3);
```

The kits and the sequencer are environments: their fields are the instruments, and a knob or a step is changed by replacing its field.
A program that calls one drum has only this one. A drum is struck by a signal that is not 0 for one sample:

```faust
process = button("claves") : ba.impulsify : kb.kit78.claves;
```

The library compiles with [faust-rs](https://github.com/grame-cncm/faust-rs) and with the C++ compiler of Faust, in single or in
double precision. Every function is documented in [docs/kickback.md](docs/kickback.md); `make check-lib` compiles and runs what the
documentation shows, with both.

## The plugin

To build it, with `faust-rs`, the headers of `faust`, CMake and a C++20 compiler:

```sh
make iplug2     # iPlug2 and the VST3 and CLAP SDKs, at pinned versions, in build/iPlug2
make plugin     # build/plugin/out/FaustKickback.{app,vst3,clap,component}; installs nothing
```

[The workflow](.github/workflows/plugins.yml) builds the same on GitHub, for macOS (Apple silicon and Intel) and Windows, and
runs Steinberg's validator and `auval` on the macOS plugins. The archives are kept with each run; a tag `vX.Y.Z` publishes them as
a [release](https://github.com/sletz/faust-kickback/releases).

The binaries are **not notarized** by Apple: on macOS, run this on the unpacked folder first.

```sh
xattr -dr com.apple.quarantine "Faust Kickback"
```

Then copy the plugins you use into the folders of `~/Library/Audio/Plug-Ins` (`Components`, `VST3`, `CLAP`), or open the
application.

## The web page

`make web-serve` serves it on <http://127.0.0.1:8110/web/>; the compiled program is in the repository. It plays from the mouse, the
computer keyboard, a touch screen or MIDI pads.

## Checked

### Against the original

`make parity` runs the JSFX in [ysfx](https://github.com/JoepVanlier/ysfx), gives both the same notes, and subtracts the results.

The original stops an instrument that has become silent, and all its instruments share one generator of noise: what a drum plays
depends on the ones before it. To compare the samples, `scripts/tap_jsfx.py` makes a copy of the JSFX whose circuits never sleep and
that has the noises of the port. The filters, the envelopes, the levels and the sequencer of the copy are the ones of the original.

| | Compared | Difference |
| --- | --- | ---: |
| Six instruments that have no noise | with the JSFX as it is | under -125 dB |
| The level of the 46 instruments | with the JSFX as it is | 0.63 dB at most: the noises are not the same |
| The 46 instruments, the knobs at their bounds, 44.1 and 96 kHz | with the copy, 56 cases | under -125 dB |
| The 29 rhythms, two together, the swing, a host that starts inside a step | with the copy, 35 cases | under -125 dB |
| The web page (WebAssembly) and the plugin (C++) | with the copy, 13 seconds of music in the three kits | under -164 dB |

`make check-robust` runs [faustcheck](https://github.com/grame-cncm/faustcheck) on the programs: controls at their bounds and jumping
between them, second `init`, two minutes at 192 kHz, other sample rates, single against double precision. No deviation is accepted.
`make plugin-test` loads the CLAP as a host does: rhythms with the transport, jumps, controllers, states, at three sample rates.

### Cost

On one core of an Apple M5 at 48 kHz: 3 % for the plugin, 6 % for the WebAssembly in Node.

## Known differences with the original

- **Nothing sleeps.** The filters, the six square waves and the noises go on between the blows, as in a machine that is switched on. The
  original empties the filters of an instrument that has become silent, and cuts the ones of the kits 78 and 66 at -40 dB.
- **Each instrument has its noise.** In the original there is one, and what a drum takes depends on the others.
- **Double precision** everywhere: the original imitates single precision in its square waves. In single precision, the port has the
  same sound, but the phases of the square waves drift after some time.
- **The knobs of the kits 78 and 66 act on the sounds that ring**, and those of the kit 80 glide in 5 ms. In the original a sound of the
  kits 78 and 66 keeps the knobs of its beginning.
- **Two blows of one circuit in the same step**, which happens when two rhythms play together: one of them is heard, the open hat before
  the closed one.
- **The rhythms can be changed**, and eight are empty. The controllers of Mz808 are back: the JSFX has none.
- **The sequencer** can play without a host, in the page and in the application.
- **The volume** of the page and of the application starts at 5, and not at 7, that goes over the full scale in some rhythms. The one of
  the plugin is at 7, as in the original.
- **Not ported**: the eleven separate outputs, the notes that the sequencer sends, and the filter of the channel 10.
- The interface is new.

## Not affiliated

This project has no link with the makers of the instruments that it models, nor with the owners of their names. The numbers of the kits
are the years of these instruments.

## License

AGPL-3.0-only, as the JSFX version, Mz808 and KoniSynth: see [LICENSE](LICENSE), and [NOTICE](NOTICE) for who wrote what and for the
additional terms of KoniSynth. Whoever serves a changed version of the web page has to give its source to those who use it.
