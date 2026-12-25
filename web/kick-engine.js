// The instrument around its Faust program, for the AudioWorklet and for Node: plugin/KickHost.h in JavaScript. It keeps the patterns,
// writes the one that plays in the controls of dsp/kickback.dsp, strikes its pads, and counts the beats, as a host does.
// Based on KoniSynth by @k0n1m4k1 - https://github.com/k0n1m4k1/KoniSynth
import { FaustWasmDsp } from "./faust-wasm-dsp.js";
import { PATTERNS, first, layer } from "./patterns.js";
import { KITS } from "./rhythms.js";

const KEPT = ["Run", "Position", "Length", "Division", "Step"]; // the controls that only the engine moves

export class KickEngine {
  /** @param {{module, json}} compiled wasm/kickback */
  constructor(compiled, sampleRate, block = 128) {
    this.dsp = new FaustWasmDsp(compiled, sampleRate, block);
    this.rate = sampleRate;
    this.beats = 0;            // since the sequencer runs
    this.controls = new Map(); // the label of a control: its place
    this.values = {};          // what the interface shows, by the same labels
    this.pads = [];
    this.parts = KITS[1].lanes.map(() => []);
    for (const [address, index] of this.dsp.controls) {
      const name = address.split("/").at(-1).replaceAll("_", " "), [, n, , part] = name.split(" ").map(Number);
      this.controls.set(name, index);
      if (address.startsWith("Steps/")) this.parts[n - 1][part - 1] = index;
      else if (address.startsWith("Pads/")) this.pads[n - 1] = index;
      else if (!KEPT.includes(name)) this.values[name] = this.dsp.exports.getParamValue(0, index);
    }
    // The ones that are not in the program. Pattern is from 1; Layer is another one over it, or 0
    Object.assign(this.values, { Pattern: 1, Layer: 0, Sequencer: 0, Velocity: 0 });
    this.controllers = new Map(); // a MIDI controller: the label of its control and its bounds
    const described = (items) => items.forEach((item) => {
      if (item.items) { described(item.items); return; }
      const [, number] = /^ctrl (\d+)$/.exec(Object.assign({}, ...(item.meta ?? [])).midi ?? "") ?? [];
      if (number) this.controllers.set(Number(number), [item.label, item.min, item.max]);
    });
    described(compiled.json.ui);
    this.patterns = first();
    this.signs = Array(this.pads.length).fill(-1);
    this.struck = new Set();   // the instruments that were heard, and the controls that MIDI or the demo moved, for the interface
    this.changed = new Set();
    this.last = -1;
    this.peak = 0;
    this.load();
  }
  read(name) { return this.dsp.exports.getParamValue(0, this.controls.get(name)); }
  write(name, value) { this.dsp.exports.setParamValue(0, this.controls.get(name), value); }

  /** A control, by its label. */
  set(name, value) {
    if (!(name in this.values)) throw new Error(`no control ${name}`);
    this.values[name] = value;
    if (this.controls.has(name)) this.write(name, value);
    if (name === "Sequencer") { this.write("Run", value > 0 ? 1 : 0); this.beats = 0; }
    if (name === "Pattern" || name === "Layer") this.load(); // it keeps its place in the bar
  }
  /** The same, from a controller or from the demo: the interface has to follow. */
  change(name, value) { this.set(name, value); this.changed.add(name); }

  runs() { return this.values.Sequencer > 0; }
  step() { return this.runs() ? this.read("Step") : -1; }
  /** The same in the chosen pattern: the one over it may have other steps. */
  shown() { const step = this.step(); return step < 0 ? step : (this.heard.own?.[step] ?? step); }
  /** Writes the chosen patterns in the program: eight steps in a number, two bits for each. */
  load() {
    const { Pattern, Layer } = this.values, pattern = this.patterns[Pattern - 1];
    this.heard = Layer ? layer(pattern, this.patterns[Layer - 1]) : pattern;
    this.write("Length", this.heard.length);
    this.write("Division", this.heard.division);
    this.parts.forEach((parts, lane) => parts.forEach((index, part) => {
      let value = 0;
      for (let i = 0; i < 8; i += 1) if (8 * part + i < this.heard.length) value |= this.heard.lanes[lane][8 * part + i] << (2 * i);
      this.dsp.exports.setParamValue(0, index, value);
    }));
  }
  /** Another pattern in the place p, from 0. */
  edit(p, pattern) {
    this.patterns[p] = pattern;
    if (this.values.Pattern === p + 1 || this.values.Layer === p + 1) this.load();
  }

  /** An instrument of the kit, from 0, struck with a strength from 0 to 1, that is an accent. */
  strike(instrument, strength = 0.75) {
    this.signs[instrument] *= -1;    // the program sees a pad that changes
    this.dsp.exports.setParamValue(0, this.pads[instrument], this.signs[instrument] * strength);
    this.struck.add(instrument);
  }
  noteOn(note, velocity = 90) {
    const { Kit, Velocity } = this.values, instrument = KITS[Kit].notes[note];
    if (instrument === undefined || velocity <= 0) return;
    const measured = Velocity > 0 && Kit > 0;
    this.strike(instrument, velocity >= (Kit === 0 ? 101 : measured ? 126 : 100) ? 1 : measured ? velocity / 127 : 0.75);
  }
  /** Silence at once. */
  allOff() {
    this.change("Sequencer", 0);
    for (const index of this.pads) this.dsp.exports.setParamValue(0, index, 0);
    this.signs.fill(-1);
    this.dsp.clear();
  }

  /** A MIDI message, of any channel. */
  midi(status, a, b) {
    switch (status & 0xf0) {
      case 0x90: this.noteOn(a, b); break;
      case 0xc0: if (a < PATTERNS) this.change("Pattern", a + 1); break;
      case 0xb0: {
        const [name, min, max] = this.controllers.get(a) ?? [];
        if (name) this.change(name, min + (b / 127) * (max - min));
        else if (a === 120 || a === 123) this.allOff();
        break;
      }
      default:
    }
  }

  /** Writes n frames, at most `block`, to `left` and `right`. */
  render(left, right, n) {
    this.write("Position", this.beats);
    if (this.runs()) this.beats += (n * this.values.Tempo) / (60 * this.rate);
    this.dsp.compute(n);
    const step = this.step();
    if (step !== this.last && step >= 0) {
      this.heard.lanes.forEach((steps, lane) => { const heard = KITS[this.values.Kit].lanes[lane]; if (steps[step] && heard >= 0) this.struck.add(heard); });
    }
    this.last = step;
    const sound = this.dsp.output(0);
    for (let i = 0; i < n; i += 1) {
      left[i] = right[i] = sound[i];
      this.peak = Math.max(this.peak, Math.abs(sound[i]));
    }
  }
}
