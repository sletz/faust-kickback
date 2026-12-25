// A pattern: its number of steps, the steps of a beat, and for each lane the strength of its steps: 0, 1 for a soft blow, 2 for a normal
// one and 3 for an accent. Its text has only the lanes that play: "16/4 BD:x.......x.x..... SD:....X.......X..."
import { LANES, RHYTHMS } from "./rhythms.js";

export const OWN = 8, PATTERNS = RHYTHMS.length + OWN, STEPS = 32;
export const SIZES = [[16, 4], [32, 4], [12, 4], [12, 3]];         // steps, and steps of a beat
export const NAMES = [...RHYTHMS.map(([name]) => name), ...Array.from({ length: OWN }, (_, i) => `User ${i + 1}`)];
const MARKS = ".oxX";
export const silent = (length = 16, division = 4) => ({ length, division, lanes: LANES.map(() => Array(STEPS).fill(0)) });

/** The pattern of a text, or null when it is not one. */
export function read(text) {
  const [size, ...rows] = String(text).trim().split(" "), at = SIZES.findIndex((s) => s.join("/") === size);
  if (at < 0) return null;
  const pattern = silent(...SIZES[at]);
  for (const row of rows) {
    const [name, steps] = row.split(":"), lane = LANES.indexOf(name);
    if (lane < 0 || steps?.length !== pattern.length || [...steps].some((c) => !MARKS.includes(c))) return null;
    [...steps].forEach((c, s) => { pattern.lanes[lane][s] = MARKS.indexOf(c); });
  }
  return pattern;
}
export function write({ length, division, lanes }) {
  const rows = lanes.map((steps, lane) => [LANES[lane], steps.slice(0, length)]).filter(([, steps]) => steps.some((v) => v));
  return [`${length}/${division}`, ...rows.map(([name, steps]) => `${name}:${steps.map((v) => MARKS[v]).join("")}`)].join(" ");
}
export const first = () => NAMES.map((_, p) => (RHYTHMS[p] ? read(RHYTHMS[p][1]) : silent()));

/** Two patterns at the same time, in one. A bar has sixteen places: a pattern of twelve steps leaves four of them empty, and the other one
 *  does not play its steps that are there. Where both play, the second one is heard. `own`: the step of `a` in each step of the whole. */
export function layer(a, b) {
  const both = [a, b], skipped = both.map(({ length, division }) => (length !== 12 ? 0 : division === 3 ? 0x8888 : 0x330));
  const played = Array.from({ length: 16 }, (_, c) => c).filter((c) => !(((skipped[0] | skipped[1]) >> c) & 1)), bars = Math.max(a.length, b.length) > 16 ? 2 : 1;
  const made = { ...silent(played.length * bars, Math.min(a.division, b.division)), own: [] };
  both.forEach((pattern, k) => {
    for (let s = 0; s < made.length; s += 1) {
      const c = played[s % played.length], own = c - Array.from({ length: c }, (_, i) => (skipped[k] >> i) & 1).reduce((x, y) => x + y, 0);
      const at = (Math.floor(s / played.length) * (skipped[k] ? 12 : 16) + own) % pattern.length;
      if (k === 0) made.own[s] = at;
      pattern.lanes.forEach((steps, lane) => { if (steps[at]) made.lanes[lane][s] = steps[at]; });
    }
  });
  return made;
}
