# Agent instructions for faust-kickback

The Faust port of Kick Back, a JSFX of [DSP-Ports-JSFX](https://github.com/chmaha/DSP-Ports-JSFX) at the commit of
`reference/UPSTREAM_COMMIT`, itself a port of [Mz808](https://github.com/simozzer/Mz808) and of the drum machine of
[KoniSynth](https://github.com/k0n1m4k1/KoniSynth). `README.md` describes the port, its validation and its known differences.

- `dsp/kickback.lib` is the DSP, a documented library: the environments `kit80`, `kit78`, `kit66` and `sequencer`.
- `dsp/kickback.dsp` is the whole instrument, sequencer included: the page and the plugin run it. `dsp/kit80.dsp` is the first kit alone.
  The controls, their labels and their MIDI controllers are only there.
- `plugin/KickHost.h` and `web/kick-engine.js` are the same host in two languages (rhythms, pads, transport, controllers), as
  `plugin/Patterns.h` and `web/patterns.js` (the text of a rhythm): change them together, then run `make parity`. They find the
  controls by their **labels**.
- `plugin/KickView.h` and `web/app.js` are the same interface.
- `make help` lists the commands. `web/wasm/` is generated and committed (`make web`): GitHub Pages serves it from `main`.
  `docs/kickback.md` and `tests/kickback_tests.dsp` come from the library (`make lib-doc`), the diagrams from `scripts/gen_diagrams.py`
  (`make diagrams`), `web/rhythms.js` and `plugin/Rhythms.h` from the JSFX (`make rhythms`). `generated/`, `build/` and
  `plugin/resources/` are never committed.

## Rules

1. **The JSFX is the reference.** A change of `dsp/` runs `make check`, `make check-robust`, `make web`, `make web-test`,
   `make plugin plugin-test` and `make -j3 parity`. Bounds are not loosened to pass; a deliberate departure goes into the *Known
   differences* of the README.
2. **The copy.** `scripts/tap_jsfx.py` keeps the circuits of the JSFX awake and gives them the noises of the port; it does not touch their
   filters, their envelopes or their levels. The script fails when a line that it changes is not found. The level of each instrument
   is also compared with the JSFX as it is.
3. **The line of KoniSynth stays**: `Based on KoniSynth by @k0n1m4k1 - https://github.com/k0n1m4k1/KoniSynth`, in the sources, at the
   bottom of the page and in the plugin. The license requires it, and the link to the source of the page too: see `NOTICE`.
4. **A hit is one sample** that is not 0, and its value is the strength of the blow. In `dsp/kickback.dsp` a pad is struck when its number
   changes: a host goes from 1 to -1, or back, to strike it again.
5. **The sequencer is in the Faust program**, and not in its hosts: they count the beats, write `Position` at each block, and write the
   steps, eight in a number. A rhythm that is chosen while another one plays takes its place at once.
6. **Two hits of one function share a circuit** (`hat(closed, open)`, `tom(i, hit, conga)`...): the last one that is struck stops the other.
7. **Both compilers.** The library and the programs compile with faust-rs and with the C++ `faust`, and hold in single precision.
8. **Nothing gets subnormal**: an envelope ends at 0 (`_ended`), and a filter that could receive exactly 0 receives 1e-20 (`_awake`).
9. **The Faust libraries first.** A block that exists in them is called, not written again.
10. The version is that of `scripts/version.py`; `CHANGELOG.md` has a section for it. A tag `vX.Y.Z` makes GitHub build and
    publish the release (`.github/workflows/plugins.yml`).
11. The names of the instruments that are modelled are not used for this project, its kits or its rhythms.
