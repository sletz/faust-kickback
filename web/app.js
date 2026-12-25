// The page: the kits, their knobs and pads, and the steps around the KickEngine of kick-processor.js. The controls, their ranges and
// their first places come from the Faust program; the kits and the rhythms from rhythms.js.
import { demo } from "./demo.js";
import { controlKey, uiItems } from "./faust-wasm-dsp.js";
import { NAMES, OWN, PATTERNS, SIZES, first as firstPatterns, read, silent, write } from "./patterns.js";
import { KITS } from "./rhythms.js";

const $ = (id) => document.getElementById(id);
const described = await fetch("wasm/kickback.json").then((r) => r.json());
let context, node;
const send = (...messages) => node?.port.postMessage(messages);
const now = { step: -1, peak: 0, demo: false };

// ---- The controls: what the program says of each, its value, and what shows it
const items = {}, settings = { Pattern: 1, Layer: 0, Sequencer: 0, Velocity: 0 }, shown = {};
for (const item of uiItems(described.ui)) {
  const path = controlKey(item.address), name = item.label, meta = Object.assign({}, ...(item.meta ?? []));
  if (item.type.endsWith("bargraph") || /^(Steps|Pads)\//.test(path) || ["Run", "Position", "Length", "Division"].includes(name)) continue;
  items[name] = { unit: meta.unit ?? "", min: item.min ?? 0, max: item.max ?? 1, step: item.step ?? 1 };
  settings[name] = item.init ?? 0;
}
settings.Volume = 5;                                                 // the original has 7, that is over the full scale of a browser
const first = { ...settings }, patterns = firstPatterns();
/** Moves a control from the page. */
function apply(name, value) { show(name, value); send(["set", name, value]); }
/** Shows a control: every knob, menu or button that is about it. */
function show(name, value) { settings[name] = value; for (const f of shown[name] ?? []) f(value); }
function watch(name, f) { (shown[name] ??= []).push(f); f(settings[name]); }

function make(tag, attributes = {}, ...children) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attributes)) e.setAttribute(k, v);
  e.append(...children);
  return e;
}
const place = (name, value) => { const { min, max } = items[name]; return (value - min) / (max - min); };
function arc(a, b) { // the part of the ring of a knob between a and b, from 0 to 1
  const p = (x) => { const r = ((-225 + 270 * x) * Math.PI) / 180; return `${(25 * Math.cos(r)).toFixed(2)} ${(25 * Math.sin(r)).toFixed(2)}`; };
  return `M${p(a)}A25 25 0 ${270 * (b - a) > 180 ? 1 : 0} 1 ${p(b)}`;
}
function written(name, x) {
  const { unit, step } = items[name];
  return `${x.toFixed(step >= 1 || Math.abs(x) >= 100 ? 0 : name === "Decay" ? 2 : name === "Swing" ? 0 : 1)}${unit && ` ${unit}`}`;
}
/** A knob: the mouse up and down, the wheel, the arrows, a double click for its first place. */
function knob(name, label = name) {
  const { min, max, step } = items[name], zero = min < 0 && max > 0 ? place(name, 0) : 0;
  const e = make("div", { class: "knob", tabindex: 0, role: "slider", "aria-label": name, "aria-valuemin": min, "aria-valuemax": max });
  e.innerHTML = `<svg viewBox="-30 -30 60 60" aria-hidden="true"><path class="track" d="${arc(0, 1)}"/><path class="value"/><circle class="cap" r="19"/><line class="mark" y1="-8" y2="-16"/></svg><b>${label}</b><output></output>`;
  const to = (x) => {
    const raw = min + Math.min(1, Math.max(0, x)) * (max - min);
    const value = Number(Math.min(max, Math.max(min, min + Math.round((raw - min) / step) * step)).toFixed(6));
    if (value !== settings[name]) apply(name, value);
  };
  const by = Math.max(step / (max - min), 0.01);
  let from = null;
  e.addEventListener("pointerdown", (p) => { e.setPointerCapture(p.pointerId); from = [p.clientY, place(name, settings[name])]; });
  e.addEventListener("pointermove", (p) => { if (from) to(from[1] + (from[0] - p.clientY) / (p.shiftKey ? 900 : 180)); });
  for (const stop of ["pointerup", "pointercancel"]) e.addEventListener(stop, () => { from = null; });
  e.addEventListener("dblclick", () => apply(name, first[name]));
  e.addEventListener("wheel", (w) => { w.preventDefault(); to(place(name, settings[name]) - Math.sign(w.deltaY) * by); }, { passive: false });
  e.addEventListener("keydown", (k) => {
    const move = { ArrowUp: by, ArrowRight: by, ArrowDown: -by, ArrowLeft: -by, PageUp: 0.1, PageDown: -0.1, Home: -1, End: 1 }[k.key];
    if (move) { k.preventDefault(); k.stopPropagation(); to(place(name, settings[name]) + move); }
  });
  watch(name, (value) => {
    const at = place(name, value);
    e.querySelector(".value").setAttribute("d", arc(Math.min(zero, at), Math.max(zero, at)));
    e.querySelector(".mark").setAttribute("transform", `rotate(${-135 + 270 * at})`);
    e.querySelector("output").textContent = written(name, value);
    e.setAttribute("aria-valuenow", value);
    e.setAttribute("aria-valuetext", written(name, value));
  });
  return e;
}

// ---- The kits. In the first one each group of knobs is a circuit, with the instruments that it makes
const CIRCUITS = [
  ["Bass", ["Level", "Tone", "Decay"], [0]], ["Snare", ["Level", "Tone", "Snappy"], [1]], ["Low Tom", ["Level", "Tuning"], [2, 3]], ["Mid Tom", ["Level", "Tuning"], [4, 5]],
  ["High Tom", ["Level", "Tuning"], [6, 7]], ["Rim", ["Level"], [8, 9]], ["Clap", ["Level"], [10, 11]], ["Cowbell", ["Level"], [12]], ["Cymbal", ["Level", "Tone", "Decay"], [13]],
  ["Open Hat", ["Level", "Decay"], [14]], ["Closed Hat", ["Level"], [15]]];
const ABOUT = ["Sixteen instruments, each a model of its circuit", "Fifteen instruments of an older machine, tuned together", "Fifteen instruments of the oldest one, tuned together"];
const CODES = [..."QWERTYUI", ..."ASDFGHJK"].map((c) => `Key${c}`);
let letters = CODES.map((c) => c.at(-1)), pads = [];
const timers = new Map();
function pad(instrument, kit) {
  const e = make("button", { class: "pad" }, KITS[kit].instruments[instrument], make("kbd", { "aria-hidden": true }, letters[instrument]));
  e.instrument = instrument;
  // A finger or the mouse strikes at once; the click of the keyboard of the computer has no pointer
  e.addEventListener("pointerdown", (p) => { if (p.button) return; const box = e.getBoundingClientRect(); strike(instrument, p.shiftKey || (p.clientY - box.top) / box.height < 0.3); });
  e.addEventListener("click", (c) => { if (!c.detail) strike(instrument, c.shiftKey); });
  return e;
}
async function strike(instrument, accent) {
  if (!node || context.state !== "running") await start();
  send(["strike", instrument, accent ? 1 : 0.75]);
}
function light(instrument) {
  for (const e of [...pads, ...names]) if (e.instrument === instrument) {
    e.classList.add("hit");
    clearTimeout(timers.get(e));
    timers.set(e, setTimeout(() => e.classList.remove("hit"), 90));
  }
}
const strips = CIRCUITS.map(([name, knobs, instruments]) => make("div", { class: "strip" }, ...knobs.map((k) => knob(`${name} ${k}`, k)), make("div", { class: "pads" }, ...instruments.map((i) => pad(i, 0)))));
const common = make("div", { class: "strip" }, ...["Tune", "Decay", "Tone", "Snappy"].map((name) => knob(name)));
const older = [1, 2].map((kit) => make("div", { class: "strip" }, make("div", { class: "pads" }, ...KITS[kit].instruments.map((_, i) => pad(i, kit)))));
const volumes = [knob("Volume"), knob("Gain", "Volume")];
const kits = KITS.map(({ name }, kit) => { const b = make("button", { role: "radio" }, name); b.addEventListener("click", () => apply("Kit", kit)); return b; });
$("kits").append(...kits);

// ---- The steps: a line for each lane, that is another instrument in each kit
const LINES = ["Bass", "Snare", "Rim", "Clap", "Closed hat", "Open hat", "Cymbal", "Cowbell", "Low tom", "High tom", "Conga", "Maracas", "Claves", "Tambourine", "Guiro"];
const chosen = () => patterns[settings.Pattern - 1], canvas = make("canvas", { id: "levels", role: "img", "aria-label": "The level of the sound over the steps" }), pen = canvas.getContext("2d");
const names = LINES.map((_, lane) => {
  const e = make("button", { class: "name", tabindex: -1 });
  e.addEventListener("click", (c) => { if (e.instrument >= 0) strike(e.instrument, c.shiftKey); });
  e.lane = lane;
  return e;
});
let cells = [], lamps = [], levels = new Float32Array(0), focused = [0, 0];
const STRENGTHS = ["silent", "soft", "normal", "accent"], NEXT = [2, 0, 3, 1];
function build() {
  const { length, division } = chosen();
  $("grid").style.setProperty("--steps", length);
  $("grid").style.setProperty("--least", length > 16 ? "22px" : "14px");
  levels = new Float32Array(8 * length);
  lamps = Array.from({ length }, (_, s) => make("div", { class: "lamp", "aria-hidden": true }, s % division ? "" : s / division + 1));
  focused = [0, 0];
  cells = LINES.map((_, lane) => Array.from({ length }, (__, s) => {
    const e = make("div", { class: s % division ? "cell" : "cell beat", role: "gridcell", tabindex: lane || s ? -1 : 0 });
    e.at = [lane, s];
    return e;
  }));
  $("grid").replaceChildren(make("span"), canvas, make("span"), ...lamps, ...cells.flatMap((line, lane) => [names[lane], ...line]));
  $("size").value = `${length}/${division}`;
}
function draw() {
  const { lanes } = chosen(), { lanes: played, instruments } = KITS[settings.Kit];
  cells.forEach((line, lane) => {
    const instrument = played[lane], none = instrument < 0, again = played.indexOf(instrument, lane + 1) > 0; // the cymbal of the kit 78 is also its open hat
    const name = none || again ? LINES[lane] : instruments[instrument];
    names[lane].textContent = name;
    names[lane].instrument = instrument;
    names[lane].classList.toggle("none", none);
    names[lane].title = none ? "This kit does not have it" : again ? `Played by the ${instruments[instrument].toLowerCase()}` : "";
    line.forEach((e, s) => { e.dataset.v = lanes[lane][s]; e.classList.toggle("none", none); e.setAttribute("aria-label", `${name}, step ${s + 1}: ${STRENGTHS[lanes[lane][s]]}`); });
  });
}
function drawLevels() {
  const ratio = devicePixelRatio || 1, w = canvas.clientWidth, h = canvas.clientHeight, steps = levels.length / 8, one = (w + 3) / steps;
  if (canvas.width !== Math.round(w * ratio) || canvas.height !== Math.round(h * ratio)) { canvas.width = Math.round(w * ratio); canvas.height = Math.round(h * ratio); }
  pen.setTransform(ratio, 0, 0, ratio, 0, 0);
  pen.clearRect(0, 0, w, h);
  levels.forEach((level, i) => {
    const x = Math.floor(i / 8) * one + ((i % 8) * (one - 3)) / 8, y = Math.max(1, Math.min(1, level) ** 0.6 * h), here = Math.floor(i / 8) === now.step;
    pen.fillStyle = here ? "#ffb238" : "#8a6428";
    pen.fillRect(x, h - y, (one - 3) / 8 + 0.3, y);
  });
}
function keep(pattern) {
  patterns[settings.Pattern - 1] = pattern;
  send(["edit", settings.Pattern - 1, pattern]);
  menus();
  try { localStorage.setItem(STORE, JSON.stringify(patterns.map(write))); } catch { /* the page works without it */ }
}
function edit(lane, s, value) {
  chosen().lanes[lane][s] = value;
  const e = cells[lane][s];
  e.dataset.v = value;
  e.setAttribute("aria-label", `${names[lane].textContent}, step ${s + 1}: ${STRENGTHS[value]}`);
  keep(chosen());
}
// A click writes; the mouse that goes on paints the same thing on the other steps. A finger that moves scrolls the page: it only taps
let brush = null, finger = false;
$("grid").addEventListener("pointerdown", (e) => {
  finger = e.pointerType === "touch";
  if (finger || !e.target.at || e.button) return;
  e.preventDefault();
  $("grid").setPointerCapture(e.pointerId);
  const [lane, s] = e.target.at;
  brush = NEXT[chosen().lanes[lane][s]];
  edit(lane, s, brush);
});
$("grid").addEventListener("click", (e) => { if (finger && e.target.at) { const [lane, s] = e.target.at; edit(lane, s, NEXT[chosen().lanes[lane][s]]); } });
$("grid").addEventListener("pointermove", (e) => { const at = brush !== null && document.elementFromPoint(e.clientX, e.clientY)?.at; if (at && chosen().lanes[at[0]][at[1]] !== brush) edit(...at, brush); });
for (const stop of ["pointerup", "pointercancel"]) $("grid").addEventListener(stop, () => { brush = null; });
$("grid").addEventListener("keydown", (k) => {
  if (!k.target.at || k.metaKey || k.ctrlKey || k.altKey) return;
  const [lane, s] = k.target.at, move = { ArrowUp: [-1, 0], ArrowDown: [1, 0], ArrowLeft: [0, -1], ArrowRight: [0, 1] }[k.key];
  if (!move && k.key !== "Enter") return;
  k.preventDefault();
  k.stopPropagation();
  if (!move) { edit(lane, s, NEXT[chosen().lanes[lane][s]]); return; }
  cells[(lane + move[0] + cells.length) % cells.length][(s + move[1] + cells[0].length) % cells[0].length].focus();
});
$("grid").addEventListener("focusin", (e) => { if (e.target.at) { cells[focused[0]][focused[1]].tabIndex = -1; focused = e.target.at; e.target.tabIndex = 0; } });

// ---- The rhythm, the one over it, its steps
const isEmpty = (p) => patterns[p].lanes.every((steps) => !steps.some((v) => v));
const options = () => [["The 29 rhythms", 0, PATTERNS - OWN], ["Yours", PATTERNS - OWN, PATTERNS]].map(([label, from, to]) => make("optgroup", { label }, ...NAMES.slice(from, to).map((name, i) => make("option", { value: from + i + 1 }, name))));
$("rhythm").append(...options());
$("layer").append(make("option", { value: 0 }, "Nothing"), ...options());
$("size").append(...[["16/4", "16"], ["32/4", "32"], ["12/4", "12, by four"], ["12/3", "12, by three"]].map(([value, text]) => make("option", { value }, text)));
function menus() { for (const select of [$("rhythm"), $("layer")]) for (const o of select.querySelectorAll("optgroup:last-child option")) o.textContent = NAMES[o.value - 1] + (isEmpty(o.value - 1) ? " (empty)" : ""); }
$("rhythm").addEventListener("change", () => apply("Pattern", Number($("rhythm").value)));
$("layer").addEventListener("change", () => apply("Layer", Number($("layer").value)));
watch("Pattern", (value) => { $("rhythm").value = value; build(); draw(); requestAnimationFrame(drawLevels); });
watch("Layer", (value) => { $("layer").value = value; });
$("size").addEventListener("change", () => {
  const old = chosen(), [length, division] = SIZES.find((s) => s.join("/") === $("size").value), pattern = { ...silent(length, division), lanes: old.lanes.map((steps) => steps.map((_, s) => (s < length ? steps[s % old.length] : 0))) };
  keep(pattern); build(); draw(); drawLevels();
});
$("clear").addEventListener("click", () => { keep(silent(chosen().length, chosen().division)); draw(); });
$("restore").addEventListener("click", () => { keep(firstPatterns()[settings.Pattern - 1]); build(); draw(); });
watch("Kit", (kit) => {
  kits.forEach((b, i) => { b.setAttribute("aria-checked", i === kit); b.tabIndex = i === kit ? 0 : -1; });
  $("about").textContent = ABOUT[kit];
  $("strips").classList.toggle("few", kit > 0);
  $("strips").replaceChildren(...(kit ? [common, older[kit - 1]] : strips));
  $("volume").replaceChildren(volumes[kit ? 1 : 0]);
  pads = [...$("strips").querySelectorAll(".pad")];
  draw();
});
$("kits").addEventListener("keydown", (k) => { const move = { ArrowRight: 1, ArrowLeft: 2 }[k.key]; if (move) { k.preventDefault(); k.stopPropagation(); const kit = (settings.Kit + move) % 3; apply("Kit", kit); kits[kit].focus(); } });
$("time").append(knob("Tempo"), knob("Swing"), knob("Accent"));

const STORE = "faust-kickback/rhythms";
try {
  JSON.parse(localStorage.getItem(STORE) ?? "[]").slice(0, PATTERNS).forEach((text, p) => { patterns[p] = read(text) ?? patterns[p]; });
} catch { /* what is there is not ours: the first rhythms */ }
menus();
show("Pattern", 1);
// The letters that are written on the keys of this keyboard, where the browser knows them
navigator.keyboard?.getLayoutMap?.().then((map) => { letters = CODES.map((c) => (map.get(c) ?? c.at(-1)).toUpperCase()); for (const e of document.querySelectorAll(".pad")) e.lastChild.textContent = letters[e.instrument]; for (const e of [...strips, ...older].flatMap((s) => [...s.querySelectorAll(".pad")])) e.lastChild.textContent = letters[e.instrument]; }).catch(() => {});

// ---- Sound
// All the clicks made while it loads wait for the same engine.
let loading;
async function load() {
  context = new AudioContext({ latencyHint: "interactive" });
  context.onstatechange = status;
  $("status").textContent = "Loading…";
  const [module] = await Promise.all([fetch("wasm/kickback.wasm").then((r) => r.arrayBuffer()).then((b) => WebAssembly.compile(b)), context.audioWorklet.addModule("kick-processor.js")]);
  node = new AudioWorkletNode(context, "kick", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { compiled: { module, json: described } } });
  node.onprocessorerror = () => { $("status").textContent = "The audio engine stopped: reload the page"; };
  node.port.onmessage = ({ data }) => telemetry(data);
  send(...patterns.map((pattern, p) => ["edit", p, pattern]), ...Object.entries(settings).map(([name, x]) => ["set", name, x]));
  node.connect(context.destination);
}
async function start() {
  await (loading ??= load());
  await context.resume();
  status();
}
function status() {
  const on = context?.state === "running" && node;
  $("audio").textContent = on ? "Audio on" : "Start audio";
  $("audio").classList.toggle("lit", !on);
  $("status").textContent = on ? `${context.sampleRate / 1000} kHz` : "Audio is off";
}
let meter = 0;
function telemetry(t) {
  const before = now.step;
  Object.assign(now, t);
  $("demo").setAttribute("aria-pressed", t.demo);
  for (const [name, value] of t.changes) show(name, value);
  t.struck.forEach(light);
  if (before !== t.step) for (const [s, on] of [[before, false], [t.step, true]]) { lamps[s]?.classList.toggle("now", on); for (const line of cells) line[s]?.classList.toggle("now", on); }
  for (const [i, level] of t.levels) if (i < levels.length) levels[i] = level;
  meter = Math.max(t.peak, meter * 0.9);
  $("meter").firstChild.style.width = `${100 * Math.max(0, 1 + Math.log10(meter + 1e-9) / 2.5)}%`; // over 50 dB
  $("meter").firstChild.classList.toggle("over", meter > 0.98);
  requestAnimationFrame(drawLevels);
}

// ---- Buttons
async function play() { if (!node || context.state !== "running") await start(); send(["demo", null]); apply("Sequencer", 1 - settings.Sequencer); }
$("play").addEventListener("click", play);
watch("Sequencer", (value) => { $("play").textContent = value ? "Stop" : "Play"; $("play").setAttribute("aria-pressed", value > 0); });
$("audio").addEventListener("click", () => (context?.state === "running" ? context.suspend() : start()));
function stop() { show("Sequencer", 0); send(["demo", null], ["allOff"]); }
$("demo").addEventListener("click", async () => { if (now.demo) stop(); else { await start(); send(["allOff"], ["demo", demo()]); } });
$("panic").addEventListener("click", stop);
$("velocity").addEventListener("click", () => apply("Velocity", 1 - settings.Velocity));
watch("Velocity", (value) => $("velocity").setAttribute("aria-pressed", value > 0));
$("reset").addEventListener("click", () => {
  for (const [name, value] of Object.entries(first)) if (name !== "Sequencer" && value !== settings[name]) apply(name, value);
  firstPatterns().forEach((pattern, p) => { patterns[p] = pattern; send(["edit", p, pattern]); });
  keep(chosen());
  build(); draw(); drawLevels();
});

addEventListener("click", (e) => { if (e.detail) e.target.closest("button")?.blur(); }); // the space bar is for Play, not for the last button clicked
addEventListener("keydown", (e) => {
  if (e.metaKey || e.ctrlKey || e.altKey || e.target.matches("select, input")) return;
  if (e.code === "Escape") stop();
  if (e.code === "Space" && !e.target.matches("button")) { e.preventDefault(); if (!e.repeat) play(); return; }
  const i = CODES.indexOf(e.code);
  if (i >= 0 && !e.repeat && i < KITS[settings.Kit].instruments.length) strike(i, e.shiftKey);
});

let access = null;
$("midi").addEventListener("click", async () => {
  if (!navigator.requestMIDIAccess) { $("status").textContent = "This browser has no MIDI input: use Chrome, Edge or Firefox"; return; }
  try {
    access ??= await navigator.requestMIDIAccess();
  } catch (e) { $("status").textContent = `MIDI refused by the browser: ${e.message}`; return; }
  await start();
  access.onstatechange = listen;
  listen();
});
function listen() {
  const inputs = [...access.inputs.values()].filter((input) => input.state === "connected");
  for (const input of inputs) input.onmidimessage = ({ data: [state, a = 0, b = 0] }) => send(["midi", state, a, b]);
  $("midi").textContent = `MIDI: ${inputs.length || "no"} input${inputs.length > 1 ? "s" : ""}`;
  $("midi").title = inputs.map((input) => input.name).join(", ") || "Plug in a MIDI keyboard: it will be found";
  $("midi").setAttribute("aria-pressed", inputs.length > 0);
}

drawLevels();
addEventListener("resize", drawLevels);
