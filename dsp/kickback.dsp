declare name "Kick Back";
declare author "Grame, after Mz808 by Simon Moscrop, KoniSynth by k0n1m4k1 and their JSFX port by chmaha";
declare license "AGPL-3.0-only";
declare version "0.5.0";

// The whole instrument: three kits, their sequencer, and the pads that the notes of a host strike.
// Based on KoniSynth by @k0n1m4k1 - https://github.com/k0n1m4k1/KoniSynth, and on Mz808 by Simon Moscrop - https://github.com/simozzer/Mz808
kb = library("kickback.lib");
ba = library("basics.lib");

rhythm(x) = hgroup("[0]Rhythm", x);
circuits(x) = hgroup("[1]Kit 80", x);
percussion(x) = hgroup("[2]Kits 78 and 66", x);
pads(x) = hgroup("[3]Pads", x);
steps(x) = vgroup("[4]Steps", x);

kit = rhythm(nentry("[0]Kit[style:menu{'80':0;'78':1;'66':2}]", 0, 0, 2, 1));
accent = rhythm(hslider("[1]Accent[midi:ctrl 14]", 5, 0, 10, 0.1)) / 10;

// The sequencer plays by itself, or with the transport of a host, that gives its Position in beats
run = rhythm(checkbox("[2]Run"));
position = rhythm(nentry("[7]Position[hidden:1]", 0, 0, 100000000, 0.0001));
division = rhythm(nentry("[6]Division", 4, 3, 4, 1));
line = kb.sequencer[
  tempo = rhythm(hslider("[3]Tempo[unit:bpm]", 120, 20, 300, 0.1));
  swing = rhythm(hslider("[4]Swing[unit:%]", 0, 0, 50, 0.1)) / 100 * (division == 4);
  division = division;
  length = int(rhythm(nentry("[5]Length", 16, 1, 32, 1)));
  // Eight steps in a number, two bits for each: 0 for nothing, 1 for a soft blow, 2 for a normal one, 3 for an accent
  level(l, s) = par(i, 4, eight(l, i)) : ba.selectn(4, s >> 3) : \(x).((int(x) >> (2 * (s & 7))) & 3) <: ba.if(_ == 3, 1, 0.45 * (_ == 1) + 0.75 * (_ == 2));
];
eight(l, i) = steps(hgroup("[%2l]Lane %n", nentry("[%i]Lane %n Part %j", first(l, i), 0, 65535, 1))) with { n = l + 1; j = i + 1; };
first(0, 0) = 2;
first(0, 1) = 34;
first(1, i) = 768 * (i < 2);
first(4, i) = 8738 * (i < 2);
first(l, i) = 0;

// The lanes are Bass, Snare, Rim, Clap, Closed Hat, Open Hat, Cymbal, Cowbell, Low Tom, High Tom, Conga, Maracas, Claves, Tambourine and
// Guiro. Each kit has its instruments for them, by their place in `play`
lanes = 15;
instruments(0) = 0, 1, 8, 10, 15, 14, 13, 12, 2, 6, 3, 11, 9, -1, -1;
instruments(1) = 0, 1, 2, -1, 3, 4, 4, 10, 8, 7, 9, 5, 6, 11, 12;
instruments(2) = 0, 1, 12, 2, 3, 4, 5, 7, 10, 9, 8, 14, 11, 6, 13;
// A pad is struck when its number changes, as hard as this number is far from 0: a host goes from 1 to -1 to strike it again
pad(v) = pads(nentry("[%2v]Pad %n", 0, -1, 1, 0.001)) : \(x).((x != x') * abs(x)) with { n = v + 1; };
blow(k, v) = (kit == k) * max(pad(v), par(l, lanes, beat(l) * (ba.take(l + 1, instruments(k)) == v)) : ba.parallelMax(lanes)) with {
  beat(l) = line.play(lanes, run, position) : ba.selector(l, lanes);
};

kit80 = par(v, 16, blow(0, v) : \(x).((x > 0) * (1 + accent * (x >= 1)))) : kb.kit80[
  bassLevel = knob(hslider("[00]Bass Level[midi:ctrl 15]", 8, 0, 10, 0.1));
  bassTone = knob(hslider("[01]Bass Tone[midi:ctrl 16]", 5, 0, 10, 0.1));
  bassDecay = knob(hslider("[02]Bass Decay[midi:ctrl 17]", 5, 0, 10, 0.1));
  snareLevel = knob(hslider("[03]Snare Level[midi:ctrl 18]", 7, 0, 10, 0.1));
  snareTone = knob(hslider("[04]Snare Tone[midi:ctrl 19]", 5, 0, 10, 0.1));
  snareSnappy = knob(hslider("[05]Snare Snappy[midi:ctrl 20]", 5, 0, 10, 0.1));
  tomLevel(0) = knob(hslider("[06]Low Tom Level[midi:ctrl 21]", 7, 0, 10, 0.1));
  tomLevel(1) = knob(hslider("[08]Mid Tom Level[midi:ctrl 23]", 7, 0, 10, 0.1));
  tomLevel(2) = knob(hslider("[10]High Tom Level[midi:ctrl 25]", 7, 0, 10, 0.1));
  tomTuning(0) = knob(hslider("[07]Low Tom Tuning[midi:ctrl 22]", 5, 0, 10, 0.1));
  tomTuning(1) = knob(hslider("[09]Mid Tom Tuning[midi:ctrl 24]", 5, 0, 10, 0.1));
  tomTuning(2) = knob(hslider("[11]High Tom Tuning[midi:ctrl 26]", 5, 0, 10, 0.1));
  rimLevel = knob(hslider("[12]Rim Level[midi:ctrl 27]", 6, 0, 10, 0.1));
  clapLevel = knob(hslider("[13]Clap Level[midi:ctrl 28]", 7, 0, 10, 0.1));
  cowbellLevel = knob(hslider("[14]Cowbell Level[midi:ctrl 29]", 6, 0, 10, 0.1));
  cymbalLevel = knob(hslider("[15]Cymbal Level[midi:ctrl 30]", 6, 0, 10, 0.1));
  cymbalTone = knob(hslider("[16]Cymbal Tone[midi:ctrl 31]", 5, 0, 10, 0.1));
  cymbalDecay = knob(hslider("[17]Cymbal Decay[midi:ctrl 102]", 5, 0, 10, 0.1));
  openLevel = knob(hslider("[18]Open Hat Level[midi:ctrl 103]", 6, 0, 10, 0.1));
  openDecay = knob(hslider("[19]Open Hat Decay[midi:ctrl 104]", 4, 0, 10, 0.1));
  closedLevel = knob(hslider("[20]Closed Hat Level[midi:ctrl 105]", 6, 0, 10, 0.1));
  volume = knob(hslider("[21]Volume[midi:ctrl 7]", 7, 0, 10, 0.1));
].play with {
  knob(x) = circuits(x) / 10;
};

others(k) = par(v, 15, blow(k, v) : \(x).(ba.if(x >= 1, 0.75 + 0.5 * accent, x)));
tune = percussion(hslider("[0]Tune[unit:st]", 0, -12, 12, 0.1));
decay = percussion(hslider("[1]Decay", 0, -1, 1, 0.01));
tone = percussion(hslider("[2]Tone[unit:%]", 50, 0, 100, 1)) / 100;
snappy = percussion(hslider("[3]Snappy[unit:%]", 50, 0, 100, 1)) / 100;
gain = percussion(hslider("[4]Gain[unit:%]", 50, 0, 100, 0.1)) / 100;
kit78 = others(1) : kb.kit78[tune = tune; decay = decay; tone = tone; snappy = snappy; volume = gain;].play;
kit66 = others(2) : kb.kit66[tune = tune; decay = decay; snappy = snappy; volume = gain;].play;

process = kit80 + kit78 + kit66 : attach(_, line.step(run, position) : rhythm(hbargraph("[8]Step[hidden:1]", 0, 31))) <: _, _;
