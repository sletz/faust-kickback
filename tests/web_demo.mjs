// The engine of the page without a browser: its demo, its rhythms, its pads, its controllers. They must sound and end in silence.
import fs from "node:fs";
import { KickEngine } from "../web/kick-engine.js";
import { demo } from "../web/demo.js";
import { NAMES, PATTERNS, first, layer, read, silent, write } from "../web/patterns.js";
import { KITS, LANES, RHYTHMS } from "../web/rhythms.js";

const root = new URL("../web/wasm/", import.meta.url), RATE = 44100, BLOCK = 128;
const compiled = { module: new WebAssembly.Module(fs.readFileSync(new URL("kickback.wasm", root))), json: JSON.parse(fs.readFileSync(new URL("kickback.json", root))) };
const db = (x) => (20 * Math.log10(x + 1e-30)).toFixed(1);
let failed = 0;
function check(good, line) { failed += !good; console.log(`${good ? "ok  " : "FAIL"} ${line}`); }
function play(kick, seconds, each = () => {}) {
  const out = [new Float32Array(BLOCK), new Float32Array(BLOCK)];
  let peak = 0, energy = 0, last = 0, at = 0;
  for (let f = 0; f < seconds * RATE; f += BLOCK) {
    each(f / RATE);
    kick.render(...out, BLOCK);
    last = 0;
    for (const x of out[0]) { if (Math.abs(x) > peak) { peak = Math.abs(x); at = f / RATE; } energy += x * x; last = Math.max(last, Math.abs(x)); }
  }
  return { peak, last, at, rms: Math.sqrt(energy / (seconds * RATE)) };
}

{
  const kick = new KickEngine(compiled, RATE, BLOCK), events = demo(), seconds = events.at(-1)[0] + 5, heard = [];
  let next = 0, before = -1;
  const t0 = performance.now();
  const { peak, last, rms, at } = play(kick, seconds, (t) => {
    for (; next < events.length && events[next][0] <= t; next += 1) { const [, method, ...args] = events[next]; kick[method](...args); }
    const step = kick.step();
    if (step >= 0 && step !== before && step === 0) heard.push(`${KITS[kick.values.Kit].name} ${NAMES[kick.values.Pattern - 1]}`);
    before = step;
  });
  check(peak > 0.3 && peak < 0.9 && last < 1e-3, `the demo: ${seconds.toFixed(1)} s, peak ${db(peak)} dB at ${at.toFixed(1)} s, rms ${db(rms)} dB, end ${db(last)} dB, ${((performance.now() - t0) / seconds / 10).toFixed(1)} % of real time`);
  check(heard.length === 20 && heard[0] === "80 Electro" && heard[8] === "78 Bossa Nova" && heard[19] === "80 Synth Pop", `its bars, each from its first step: ${heard.filter((x, i) => x !== heard[i - 1]).join(", ")}`);
}
{
  check(NAMES.length === PATTERNS && RHYTHMS.every(([, text]) => write(read(text)) === text) && ["", "16/4 BD:x", "16/4 XX:................", "16/4 BD:x..............z", "15/4"].every((text) => read(text) === null), `${RHYTHMS.length} rhythms, to text and back`);
  const all = first(), both = layer(all[0], all[NAMES.indexOf("Shuffle")]);
  check(both.length === 12 && both.division === 3 && both.own.join() === "0,1,2,4,5,6,8,9,10,12,13,14" && layer(all[0], silent()).lanes.join() === all[0].lanes.join(), "two rhythms together");
}
{
  // Every rhythm in every kit, at the first settings of the page: it sounds, and does not saturate the output
  let loudest = 0, quietest = 9, which = "";
  for (let kit = 0; kit < 3; kit += 1) for (let p = 1; p <= RHYTHMS.length; p += 1) {
    const kick = new KickEngine(compiled, RATE, BLOCK);
    for (const [name, value] of [["Volume", 5], ["Kit", kit], ["Pattern", p], ["Sequencer", 1]]) kick.set(name, value);
    const { peak } = play(kick, 2);
    if (peak > loudest) { loudest = peak; which = `${KITS[kit].name} ${NAMES[p - 1]}`; }
    quietest = Math.min(quietest, peak);
  }
  check(loudest < 1 && quietest > 0.05, `the rhythms in the three kits: from ${db(quietest)} to ${db(loudest)} dB (${which})`);
}
{
  const kick = new KickEngine(compiled, RATE, BLOCK);
  play(kick, 0.1);
  kick.set("Sequencer", 1);
  play(kick, 60 / 120 + 0.05);
  check(kick.step() === 4 && kick.struck.has(1), "the second beat starts at the fifth step");
  kick.set("Pattern", NAMES.indexOf("Shuffle") + 1);
  play(kick, 0.01);
  check(kick.step() === 3 && kick.heard.length === 12, "another rhythm keeps the place in the bar");
  const own = PATTERNS;
  kick.set("Pattern", own);
  play(kick, 2);
  check(play(kick, 1).peak < 1e-3, "an empty pattern is silent");
  const mine = silent();
  mine.lanes[LANES.indexOf("CB")][8] = 3;
  kick.edit(own - 1, mine);
  check(play(kick, 2).peak > 0.05, "a step that is written while it plays is heard");
  kick.set("Sequencer", 0);
  play(kick, 2);
  check(play(kick, 1).last < 1e-4 && kick.step() === -1, "it stops");
}
{
  for (let kit = 0; kit < 3; kit += 1) {
    const { instruments, notes } = KITS[kit], heard = instruments.map((_, i) => {
      const kick = new KickEngine(compiled, RATE, BLOCK);
      kick.set("Kit", kit);
      kick.strike(i);
      const one = play(kick, 0.3).peak;
      play(kick, 2);
      kick.strike(i, 1);
      return [one, play(kick, 0.3).peak];
    });
    check(heard.every(([a, b]) => a > 0.01 && b > a) && Object.values(notes).every((i) => i < instruments.length), `kit ${KITS[kit].name}: ${instruments.length} pads, louder with an accent`);
  }
  const kick = new KickEngine(compiled, RATE, BLOCK);
  kick.noteOn(36, 90); const bass = play(kick, 0.2).peak; kick.allOff();
  check(bass > 0.1 && play(kick, 0.1).peak < 1e-12, "a MIDI note strikes, and all off is silence at once");
  for (const [status, a, b, name, value] of [[0xb0, 17, 127, "Bass Decay", 10], [0xb1, 7, 0, "Volume", 0], [0xb0, 104, 127, "Open Hat Decay", 10], [0xc9, 6, 0, "Pattern", 7]]) {
    kick.midi(status, a, b);
    check(Math.abs(kick.values[name] - value) < 1e-6 && kick.changed.has(name), `MIDI: ${name} ${value}`);
  }
}
process.exit(failed);
