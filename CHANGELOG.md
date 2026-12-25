# Changelog

## 0.5.0

First version: the Faust port of Kick Back, the JSFX version of Mz808 and of the drum machine of KoniSynth.

- `dsp/kickback.lib`: the three kits, 46 instruments, and the sequencer with its swing.
- `dsp/kickback.dsp`, the three kits and their sequencer, and `dsp/kit80.dsp`, the first kit for MIDI pads.
- `docs/kickback.md`, its documentation, with diagrams of the instrument, of the bass drum, of the metal, of the older kits, of the
  sequencer and of the functions.
- A web page, and an iPlug2 plugin: standalone, VST3, CLAP and Audio Unit, with 29 rhythms and eight empty ones, that follow the transport
  of the host.
- Tests against the JSFX, run by ysfx.
