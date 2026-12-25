// The instrument around its Faust program: the patterns, the pads, and what the notes become. web/kick-engine.js is the same in JavaScript.
// No allocation after the constructor.
// Based on KoniSynth by @k0n1m4k1 - https://github.com/k0n1m4k1/KoniSynth
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#define FAUSTFLOAT double
#include "../generated/kickback_dsp.h"
#include "Patterns.h"

namespace faustkick {

// What the Faust program says of a control. `zone` is null for the ones of the host: Pattern, Layer, Sequencer, Velocity.
struct Control {
    std::string part, name, unit;                        // the group that it is in; its label
    double first = 0, lowest = 0, highest = 1, step = 1;
    std::vector<std::string> menu;                       // from `lowest`
    FAUSTFLOAT *zone = nullptr;
    int controller = -1;                                 // the MIDI one that moves it
};

struct Reader final : UI {
    std::vector<Control> controls;
    std::map<std::string, FAUSTFLOAT *> others;          // the steps, the pads, what the host moves and the bargraph, by their label
    void openTabBox(const char *n) override { groups.push_back(n); }
    void openHorizontalBox(const char *n) override { groups.push_back(n); }
    void openVerticalBox(const char *n) override { groups.push_back(n); }
    void closeBox() override { groups.pop_back(); }
    void addButton(const char *n, FAUSTFLOAT *z) override { others[n] = z; }
    void addCheckButton(const char *n, FAUSTFLOAT *z) override { others[n] = z; }
    void addVerticalSlider(const char *n, FAUSTFLOAT *z, FAUSTFLOAT a, FAUSTFLOAT b, FAUSTFLOAT c, FAUSTFLOAT d) override { add(n, z, a, b, c, d); }
    void addHorizontalSlider(const char *n, FAUSTFLOAT *z, FAUSTFLOAT a, FAUSTFLOAT b, FAUSTFLOAT c, FAUSTFLOAT d) override { add(n, z, a, b, c, d); }
    void addNumEntry(const char *n, FAUSTFLOAT *z, FAUSTFLOAT a, FAUSTFLOAT b, FAUSTFLOAT c, FAUSTFLOAT d) override { add(n, z, a, b, c, d); }
    void addHorizontalBargraph(const char *n, FAUSTFLOAT *z, FAUSTFLOAT, FAUSTFLOAT) override { others[n] = z; }
    void addVerticalBargraph(const char *n, FAUSTFLOAT *z, FAUSTFLOAT, FAUSTFLOAT) override { others[n] = z; }
    void addSoundfile(const char *, const char *, Soundfile **) override {}
    void declare(FAUSTFLOAT *z, const char *key, const char *value) override {
        if (!std::strcmp(key, "unit")) units[z] = value;
        if (!std::strcmp(key, "midi") && !std::strncmp(value, "ctrl ", 5)) controllers[z] = std::atoi(value + 5);
    }

private:
    std::vector<std::string> groups;
    std::map<FAUSTFLOAT *, std::string> units;
    std::map<FAUSTFLOAT *, int> controllers;
    void add(const char *name, FAUSTFLOAT *zone, double first, double lowest, double highest, double step) {
        const std::string part = groups.size() > 1 ? groups[1] : "", label = name;
        if (part == "Steps" || part == "Pads" || label == "Run" || label == "Position" || label == "Length" || label == "Division") { others[label] = zone; return; }
        Control c;
        c.part = part; c.name = label; c.unit = units[zone]; c.first = first; c.lowest = lowest; c.highest = highest; c.step = step; c.zone = zone;
        if (const auto found = controllers.find(zone); found != controllers.end()) c.controller = found->second;
        if (label == "Kit") for (const auto &kit : kits) c.menu.push_back(kit.name);
        controls.push_back(std::move(c));
    }
};

class Kick {
public:
    static constexpr int padCount = 16, bins = 8;        // the levels that the interface draws over each step
    Kick() : program(std::make_unique<kickback_dsp>()) {
        Reader reader;
        program->buildUserInterface(&reader);
        controls = std::move(reader.controls);
        std::vector<std::string> names;
        for (int p = 0; p < patternCount; ++p) names.push_back(nameOf(p));
        host("Pattern", 1, names);
        names.insert(names.begin(), "Nothing");
        host("Layer", 0, names);
        host("Sequencer", 0, {"Off", "On"});
        host("Velocity", 0, {"Off", "On"});
        for (std::size_t i = 0; i < controls.size(); ++i) places[controls[i].name] = int(i);
        kit = place("Kit"); pattern = place("Pattern"); over = place("Layer"); sequencer = place("Sequencer"); velocity = place("Velocity"); tempo = place("Tempo");
        const auto zone = [&reader](const std::string &name) { return reader.others.at(name); };
        for (int i = 0; i < padCount; ++i) pads[std::size_t(i)] = zone("Pad " + std::to_string(i + 1));
        for (int l = 0; l < laneCount; ++l) for (int k = 0; k < 4; ++k) parts[std::size_t(l)][std::size_t(k)] = zone("Lane " + std::to_string(l + 1) + " Part " + std::to_string(k + 1));
        turning = zone("Run"); position = zone("Position"); length = zone("Length"); division = zone("Division"); now = zone("Step");
        for (int p = 0; p < patternCount; ++p) patterns[std::size_t(p)] = firstOf(p);
        values.resize(controls.size());
        moved.assign(controls.size(), false);
        prepare(48000);
    }
    int place(const std::string &name) const { return places.at(name); }

    // Not from the audio thread. The controls come back to their first place; the patterns stay.
    void prepare(double r) {
        rate = r;
        program->init(int(rate));
        for (std::size_t i = 0; i < controls.size(); ++i) values[i] = controls[i].first;
        signs.fill(-1);
        beats = 0; last = -1; since = 0;
        load();
    }
    double value(int control) const { return values[std::size_t(control)]; }
    void set(int control, double x) {
        values[std::size_t(control)] = x;
        if (auto *zone = controls[std::size_t(control)].zone) *zone = x;
        if (control == pattern || control == over) load();       // it keeps its place in the bar
        if (control == sequencer) { beats = 0; run(); }
    }
    // The same, from a controller: the host and the interface have to follow (`moved`).
    void change(int control, double x) { set(control, x); moved[std::size_t(control)] = true; }

    // The transport of the host, at the start of a block: its position is in beats. Without one the instrument counts them itself
    void transport(bool running, double where) { hosted = true; playing = running; run(); *position = where; }
    bool runs() const { return value(sequencer) > 0 && playing; }
    int step() const { return runs() ? int(*now) : -1; }
    // The same in the chosen pattern: the one over it may have other steps
    int shown() const { return runs() ? heard.own[std::size_t(std::clamp(int(*now), 0, stepCount - 1))] : -1; }

    void edit(int p, const Pattern &made) {
        patterns[std::size_t(p)] = made;
        if (p + 1 == int(value(pattern)) || p + 1 == int(value(over))) load();
    }

    // An instrument of the kit, from 0, struck with a strength from 0 to 1, that is an accent
    void strike(int instrument, double strength = .75) {
        auto &sign = signs[std::size_t(instrument)];
        *pads[std::size_t(instrument)] = (sign = -sign) * strength;      // the program sees a pad that changes
        struck |= 1u << instrument;
    }
    void noteOn(int note, int v = 90) {
        const int k = int(value(kit)), instrument = kits[k].notes[note & 127];
        if (instrument < 0 || v <= 0) return;
        const bool measured = k > 0 && value(velocity) > 0;
        strike(instrument, v >= (k == 0 ? 101 : measured ? 126 : 100) ? 1 : measured ? v / 127. : .75);
    }
    // Silence at once
    void allOff() {
        for (auto *pad : pads) *pad = 0;
        signs.fill(-1);
        program->instanceClear();
    }

    // A MIDI message, of any channel
    void midi(int status, int a, int b) {
        switch (status & 0xf0) {
        case 0x90: noteOn(a, b); break;
        case 0xc0: if (a < patternCount) change(pattern, a + 1); break;
        case 0xb0:
            if (a == 120 || a == 123) { allOff(); break; }
            for (std::size_t i = 0; i < controls.size(); ++i) if (const auto &c = controls[i]; c.controller == a) change(int(i), c.lowest + b / 127. * (c.highest - c.lowest));
            break;
        default: break;
        }
    }

    template <class Sample> void render(Sample *left, Sample *right, int frames) {
        for (int done = 0; done < frames; done += block) {
            const int n = std::min(block, frames - done);
            if (!hosted) {
                *position = beats;
                if (runs()) beats += n * value(tempo) / (60 * rate);
            }
            FAUSTFLOAT *to[] = {made[0], made[1]};
            program->compute(n, nullptr, to);
            double peak = 0;
            for (int i = 0; i < n; ++i) { left[done + i] = Sample(made[0][i]); right[done + i] = Sample(made[1][i]); peak = std::max(peak, std::abs(made[0][i])); }
            follow(n, float(peak));
        }
    }

    std::vector<Control> controls;
    std::vector<char> moved;                             // by change()
    int kit, pattern, over, sequencer, velocity, tempo;  // the places of these controls
    unsigned struck = 0;                                 // the instruments that were heard: a bit for each, that the interface takes away
    std::atomic<float> *levels = nullptr;                // where the interface wants the level of the sound over the steps

private:
    static constexpr int block = 64;
    std::unique_ptr<kickback_dsp> program;
    std::map<std::string, int> places;
    std::vector<double> values;
    std::array<Pattern, patternCount> patterns{};
    Heard heard;
    std::array<FAUSTFLOAT *, padCount> pads{};
    std::array<std::array<FAUSTFLOAT *, 4>, laneCount> parts{};
    std::array<int, padCount> signs{};
    FAUSTFLOAT *turning, *position, *length, *division, *now;
    double rate = 48000, beats = 0, made[2][block]{};
    bool hosted = false, playing = true;
    int last = -1, since = 0;

    void host(const char *name, double first, std::vector<std::string> menu) {
        Control c;
        c.part = "Rhythm"; c.name = name; c.first = first; c.lowest = first > 0 ? 1 : 0; c.highest = c.lowest + double(menu.size()) - 1; c.menu = std::move(menu);
        controls.push_back(std::move(c));
    }
    void run() { *turning = runs(); }
    // Writes the chosen patterns in the program: eight steps in a number, two bits for each
    void load() {
        const auto &chosen = patterns[std::size_t(value(pattern)) - 1];
        const int second = int(value(over));
        heard = second ? layer(chosen, patterns[std::size_t(second) - 1]) : alone(chosen);
        *length = heard.length;
        *division = heard.division;
        for (std::size_t l = 0; l < laneCount; ++l) for (int k = 0; k < 4; ++k) parts[l][std::size_t(k)][0] = double(heard.lanes[l] >> (16 * k) & 0xffff);
    }
    void follow(int n, float peak) {
        const int s = step();
        if (s != last) {
            if (s >= 0) for (int l = 0; l < laneCount; ++l) if (const int i = kits[int(value(kit))].lanes[l]; i >= 0 && heard.at(l, s)) struck |= 1u << i;
            last = s;
            since = 0;
        }
        if (levels && s >= 0) levels[bins * shown() + std::min(bins - 1, int(bins * since * value(tempo) * heard.division / (60 * rate)))] = peak;
        since += n;
    }
};

} // namespace faustkick
