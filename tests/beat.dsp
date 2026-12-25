// The three kits, that play all their instruments again and again: for the tests, that have no hands
kb = library("kickback.lib");
ba = library("basics.lib");

knob(x) = x / 10;
kit80 = kb.kit80[
  bassTone = knob(hslider("Bass Tone", 5, 0, 10, 0.1));
  bassDecay = knob(hslider("Bass Decay", 5, 0, 10, 0.1));
  bassLevel = knob(hslider("Bass Level", 8, 0, 10, 0.1));
  snareTone = knob(hslider("Snare Tone", 5, 0, 10, 0.1));
  snareSnappy = knob(hslider("Snare Snappy", 5, 0, 10, 0.1));
  tomTuning(i) = knob(hslider("Tom Tuning", 5, 0, 10, 0.1));
  cymbalTone = knob(hslider("Cymbal Tone", 5, 0, 10, 0.1));
  cymbalDecay = knob(hslider("Cymbal Decay", 5, 0, 10, 0.1));
  openDecay = knob(hslider("Open Hat Decay", 4, 0, 10, 0.1));
  volume = knob(hslider("Volume", 7, 0, 10, 0.1));
];
tune = hslider("Tune", 0, -12, 12, 0.1);
decay = hslider("Decay", 0, -1, 1, 0.01);
snappy = hslider("Snappy", 0.5, 0, 1, 0.01);
rhythm(n) = kb.sequencer[tempo = 240; swing = hslider("Swing", 0, 0, 0.5, 0.001); length = 32; level(lane, s) = (s % n) == lane;];

process = (rhythm(16).play(16, 1, 0) : kit80.play), (rhythm(15).play(15, 1, 0) : kb.kit78[tune = tune; decay = decay; snappy = snappy;].play),
          (rhythm(15).play(15, 1, 0) : kb.kit66[tune = tune; decay = decay; snappy = snappy;].play);
