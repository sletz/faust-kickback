declare name "Kit 80";
declare author "Grame, after Mz808 by Simon Moscrop and its JSFX port by chmaha";
declare license "AGPL-3.0-only";
declare version "0.5.0";
declare options "[midi:on]";

// The circuits alone, for the architectures of Faust that have MIDI: sixteen buttons, with the notes of the drums of General MIDI
kb = library("kickback.lib");
ba = library("basics.lib");

hits = button("[00]Bass[midi:key 36]"), button("[01]Snare[midi:key 38]"), button("[02]Low Tom[midi:key 43]"), button("[03]Low Conga[midi:key 64]"), button("[04]Mid Tom[midi:key 47]"),
  button("[05]Mid Conga[midi:key 63]"), button("[06]High Tom[midi:key 50]"), button("[07]High Conga[midi:key 62]"), button("[08]Rim[midi:key 37]"), button("[09]Claves[midi:key 75]"),
  button("[10]Clap[midi:key 39]"), button("[11]Maracas[midi:key 70]"), button("[12]Cowbell[midi:key 56]"), button("[13]Cymbal[midi:key 49]"), button("[14]Open Hat[midi:key 46]"),
  button("[15]Closed Hat[midi:key 42]");
kit = kb.kit80[
  bassTone = knob(hslider("[0]Bass Tone", 5, 0, 10, 0.1));
  bassDecay = knob(hslider("[1]Bass Decay", 5, 0, 10, 0.1));
  snareTone = knob(hslider("[2]Snare Tone", 5, 0, 10, 0.1));
  snareSnappy = knob(hslider("[3]Snare Snappy", 5, 0, 10, 0.1));
  tomTuning(i) = knob(hslider("[4]Tuning", 5, 0, 10, 0.1));
  cymbalTone = knob(hslider("[5]Cymbal Tone", 5, 0, 10, 0.1));
  cymbalDecay = knob(hslider("[6]Cymbal Decay", 5, 0, 10, 0.1));
  openDecay = knob(hslider("[7]Open Hat Decay", 4, 0, 10, 0.1));
  volume = knob(hslider("[8]Volume", 7, 0, 10, 0.1));
];
knob(x) = hgroup("[1]Knobs", x) / 10;

process = hgroup("[0]Pads", hits) : par(i, 16, ba.impulsify) : kit.play <: _, _;
