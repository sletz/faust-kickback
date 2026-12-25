// The demo of the page: rhythms of the three kits, and a hand on the knobs. [time, method of KickEngine, arguments...]
import { NAMES } from "./patterns.js";

const TEMPO = 116, BAR = 240 / TEMPO, place = (name) => NAMES.indexOf(name) + 1;
// The bar where each of them starts: its kit, its rhythm, and another one over it
const LINE = [[0, 0, "Electro"], [4, 0, "Funk"], [6, 0, "Funk", "Latin Swing"], [8, 1, "Bossa Nova"], [10, 1, "Samba"], [12, 2, "Merengue"], [14, 2, "Rock 2"], [16, 0, "Hip Hop"], [18, 0, "Synth Pop"]];
const END = 20;
// A knob, and where it is at the start of some bars: between two of them it turns
const HANDS = {
  "Bass Decay": [[0, 4], [2, 9], [4, 5], [16, 5], [18, 8], [20, 9]],
  "Bass Tone": [[0, 3], [2, 6], [4, 5]],
  "Snare Snappy": [[4, 3], [7, 8], [16, 5]],
  "Closed Hat Level": [[0, 5], [4, 6], [16, 4], [19, 7]],
  "Cowbell Level": [[0, 3], [3, 6]],
  "Mid Tom Tuning": [[6, 3], [8, 8]],
  Tune: [[8, 0], [10, 0], [11, 3], [12, 0], [14, -4], [15, 0]],
  Swing: [[0, 0], [4, 0], [5, 18], [8, 0], [16, 25], [18, 0]],
};
const FIXED = { Tempo: TEMPO, Accent: 4, Layer: 0, Volume: 4.8, Gain: 50, Decay: 0, Tone: 50, Snappy: 50, "Bass Level": 8, "Snare Level": 7 };

export function demo() {
  const events = Object.entries(FIXED).map(([name, value]) => [0, "change", name, value]);
  for (const [bar, kit, rhythm, over] of LINE) {
    // Chosen just before the bar: its first step is the first one that is heard
    const t = Math.max(0, bar * BAR - 0.02);
    events.push([t, "change", "Kit", kit], [t, "change", "Pattern", place(rhythm)], [t, "change", "Layer", over ? place(over) : 0]);
  }
  events.push([0, "change", "Sequencer", 1]);
  for (const [name, places] of Object.entries(HANDS)) {
    places.slice(1).forEach(([end, to], i) => {
      const [start, from] = places[i];
      const round = (x) => Math.round(10 * x) / 10;
      events.push([end * BAR - 0.001, "change", name, to]);
      for (let t = start; t < end; t += 1 / 16) if (from !== to || t === start) events.push([t * BAR, "change", name, round(from + ((to - from) * (t - start)) / (end - start))]);
    });
  }
  // The last blow: a bass drum and a cymbal that ring
  const last = END * BAR;
  events.push([last - 0.02, "change", "Sequencer", 0], [last - 0.02, "change", "Cymbal Decay", 9], [last, "strike", 0, 1], [last, "strike", 13, 0.75], [last + 3, "change", "Cymbal Decay", 5], [last + 3, "change", "Pattern", 1]);
  return events.sort((a, b) => a[0] - b[0]);
}
