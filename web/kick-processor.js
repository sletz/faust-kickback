// AudioWorklet of the page: KickEngine in the audio thread.
import { KickEngine } from "./kick-engine.js";

const BINS = 8; // the levels that the page draws over each step

registerProcessor("kick", class extends AudioWorkletProcessor {
  constructor({ processorOptions: { compiled } }) {
    super();
    this.kick = new KickEngine(compiled, sampleRate);
    this.wait = 0;
    this.score = null;
    this.at = -1;
    this.since = 0;
    this.levels = [];
    this.port.onmessage = ({ data }) => {
      for (const [name, ...args] of data) {
        if (name === "demo") this.score = args[0] && { events: args[0], next: 0, time: 0 };
        else this.kick[name](...args);
      }
    };
  }
  process(_, [out]) {
    const n = out[0].length, s = this.score, { kick } = this;
    if (s) {                                   // [time, name of a method, its arguments...], sorted
      while (s.next < s.events.length && s.events[s.next][0] <= s.time) {
        const [, name, ...args] = s.events[s.next];
        kick[name](...args);
        s.next += 1;
      }
      s.time += n / sampleRate;
      if (s.next === s.events.length) this.score = null;
    }
    const before = kick.peak;
    kick.peak = 0;
    kick.render(out[0], out[1] ?? out[0], n);
    const step = kick.shown();
    if (step !== this.at) { this.at = step; this.since = 0; }
    if (step >= 0) this.levels.push([BINS * step + Math.min(BINS - 1, Math.floor((BINS * this.since * kick.values.Tempo * kick.heard.division) / (60 * sampleRate))), kick.peak]);
    this.since += n;
    kick.peak = Math.max(before, kick.peak);
    if ((this.wait -= n) <= 0) {
      this.wait += sampleRate / 45;
      this.port.postMessage({ step, struck: [...kick.struck], levels: this.levels, peak: kick.peak, demo: this.score !== null, changes: [...kick.changed].map((name) => [name, kick.values[name]]) });
      kick.peak = 0;
      this.levels = [];
      kick.struck.clear();
      kick.changed.clear();
    }
    return true;
  }
});
