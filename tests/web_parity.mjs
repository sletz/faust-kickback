// The engine of the page against the JSFX, on a stretch of music with all that a player does: notes, knobs, rhythms that follow the
// host and that change while they play, two at a time, in the three kits.
//   node tests/web_parity.mjs events > build/events.txt      the arguments of tests/render_jsfx.cpp
//   node tests/web_parity.mjs compare build/jsfx.f64 [worst accepted, dB]
import fs from "node:fs";
import { KickEngine } from "../web/kick-engine.js";

const RATE = 48000, BLOCK = 128, FRAMES = Math.floor((13 * RATE) / BLOCK) * BLOCK, TEMPO = 126.23; // no step starts on a sample: there, a rounding decides
const events = [], at = (seconds) => Math.round((seconds * RATE) / BLOCK) * BLOCK;
const midi = (t, status, a, b = 0) => events.push([at(t), status, a, b]);
// A control that MIDI does not move: a slider of the JSFX, from 1. Its number is 200 here
const slider = (t, name, index, value, theirs = value) => events.push([at(t), 200, name, value, `slider=${index}:${theirs}@${at(t)}`]);
const kit = (t, value) => slider(t, "Kit", 1, value, 2 - value);          // the other way round in the JSFX
events.push([0, 200, "Tempo", TEMPO, `bpm=${TEMPO}`]);
kit(0, 0); slider(0, "Pattern", 2, 4); slider(0, "Swing", 4, 20); slider(0, "Accent", 5, 7);
slider(0, "Bass Decay", 14, 7.5); slider(0, "Bass Tone", 13, 2.5); slider(0, "Snare Snappy", 17, 8); slider(0, "Cymbal Decay", 29, 2); slider(0, "Volume", 33, 8);
[36, 38, 42, 46, 41, 64, 56, 49, 37, 39, 70, 42].forEach((note, i) => midi(0.1 + 0.07 * i, 0x99, note, i % 3 ? 90 : 120));
events.push([at(1), 200, "Sequencer", 1, `play=${TEMPO}:0@${at(1)}`]);
slider(3.1, "Pattern", 2, 2); slider(4.2, "Layer", 3, 18); slider(5.4, "Layer", 3, 0); midi(5.6, 0x99, 50, 110);
slider(5.4, "Pattern", 2, 17);
kit(7.02, 1); slider(7.02, "Pattern", 2, 8); slider(8.9, "Velocity", 10, 1); midi(9, 0x99, 62, 40); midi(9.3, 0x99, 74, 126); midi(9.3, 0x99, 81, 70);
kit(10.03, 2); slider(10.03, "Pattern", 2, 18); slider(11.5, "Pattern", 2, 29); midi(11.7, 0x99, 58, 100);
events.sort((a, b) => a[0] - b[0]);

const [what, file, worst = "-60"] = process.argv.slice(2);
if (what === "events") {
  console.log([RATE, FRAMES, ...events.map((e) => e[4] ?? e.join(":"))].join(" "));
} else if (what === "moves") {                                                         // for tests/compare_kick.cpp
  console.log([RATE, FRAMES, ...events.map((e) => (e[1] === 200 ? `"${e[0]}:${e[2]}=${e[3]}"` : e.join(":")))].join(" "));
} else {
  const root = new URL("../web/wasm/", import.meta.url);
  const kick = new KickEngine({ module: new WebAssembly.Module(fs.readFileSync(new URL("kickback.wasm", root))), json: JSON.parse(fs.readFileSync(new URL("kickback.json", root))) }, RATE, BLOCK);
  const bytes = fs.readFileSync(file), theirs = new Float64Array(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.length));
  const out = [new Float64Array(BLOCK), new Float64Array(BLOCK)];
  let next = 0, difference = 0, energy = 0, peak = 0, gap = 0, where = 0;
  const t0 = performance.now();
  for (let f = 0; f < FRAMES; f += BLOCK) {
    for (; next < events.length && events[next][0] <= f; next += 1) { const [, status, a, b] = events[next]; if (status === 200) kick.set(a, b); else kick.midi(status, a, b); }
    kick.render(...out, BLOCK);
    for (let i = 0; i < 2 * BLOCK; i += 1) {
      const x = theirs[2 * f + i], d = Math.abs(x - out[i % 2][i >> 1]);
      difference += d * d; energy += x * x; peak = Math.max(peak, Math.abs(x));
      if (d > gap) { gap = d; where = f; }
    }
    if (process.env.EACH && f % 12000 < BLOCK) { console.log((f / RATE).toFixed(2), (10 * Math.log10(difference / energy)).toFixed(1)); difference = energy = 0; }
  }
  const time = (performance.now() - t0) / (FRAMES / RATE) / 10, db = 20 * Math.log10(gap / peak);
  console.log(`the page against the JSFX: worst difference ${db.toFixed(1)} dB under the peak, at ${(where / RATE).toFixed(2)} s (rms ${(10 * Math.log10(difference / energy)).toFixed(1)} dB), ${time.toFixed(1)} % of real time`);
  process.exit(db <= Number(worst) ? 0 : 1);
}
