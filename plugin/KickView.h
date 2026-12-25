// The interface: the kits with their knobs and their pads, the rhythm and its steps. The same as the page (web/app.js). One control draws
// everything from the parameters and from the rhythms, at each frame: it follows the host and MIDI.
#pragma once
#include "FaustKickback.h"
#include "IControls.h"
#include <functional>

using namespace iplug;
using namespace igraphics;

namespace look {
const IColor night{255, 18, 16, 15}, panel{255, 31, 27, 25}, well{255, 21, 18, 17}, edge{255, 69, 64, 59}, steel{255, 181, 172, 163}, paper{255, 245, 239, 230}, glow{255, 255, 178, 56},
    hot{255, 255, 95, 60}, soft{255, 125, 90, 36}, quiet{255, 160, 150, 140}, dim{255, 109, 100, 92}, ink{255, 36, 21, 0}, beat{255, 43, 37, 33}, plate{255, 44, 38, 34}, cap{255, 12, 10, 9},
    rim{255, 100, 91, 82}, trace{255, 138, 100, 40};
constexpr float margin = 14, left = 26, top = 50, stripsTop = 94, stripsBottom = 376, barTop = 386, barBottom = 452, gridTop = 458;
inline IText label(float size, const IColor &color, EAlign align = EAlign::Center) { return IText(size, color, "Roboto-Regular", align, EVAlign::Middle); }
}

class KickView final : public IControl {
public:
    KickView(const IRECT &r, FaustKickback &p) : IControl(r), plug(p) {}
    bool IsDirty() override { return true; }             // the steps move by themselves

    void Draw(IGraphics &g) override {
        using namespace look;
        hits.clear();
        pads.clear();
        const unsigned struck = plug.display.struck.exchange(0);
        for (int i = 0; i < faustkick::Kick::padCount; ++i) lights[i] = struck >> i & 1 ? 3 : std::max(0, lights[i] - 1);
        const float right = mRECT.R - margin, inner = right - (left - margin), gridBottom = gridTop + levelRow + lampRow + faustkick::laneCount * row;
        g.FillRect(night, mRECT);
        g.DrawText(label(22, paper, EAlign::Near), "Faust Kickback", {margin, 8, 190, 42});
        g.DrawText(label(12, quiet, EAlign::Near), "version " PLUG_VERSION_STR, {160, 11, 300, 43});
        button(g, {right - 76, 9, right, 41}, "GitHub", false, [this] { GetUI()->OpenURL(PLUG_URL_STR); });
        button(g, {right - 160, 9, right - 84, 41}, "Stop all", false, [this] { plug.display.panic = true; if (FaustKickback::alone) choose(at("Sequencer"), 0); });
        g.FillRoundRect(panel, {margin, top, right, gridBottom + 8}, 12);
        g.DrawRoundRect(edge, {margin, top, right, gridBottom + 8}, 12);
        const int kit = int(value(at("Kit")));
        g.DrawText(label(14, quiet, EAlign::Near), "Kit", {left, top + 8, left + 28, top + 38});
        for (int k = 0; k < 3; ++k) button(g, {left + 30 + 56.f * k, top + 8, left + 82 + 56.f * k, top + 38}, faustkick::kits[k].name, k == kit, [this, k] { choose(at("Kit"), k); });
        static constexpr const char *about[] = {"Sixteen instruments, each a model of its circuit", "Fifteen instruments of an older machine, tuned together", "Fifteen instruments of the oldest one, tuned together"};
        g.DrawText(label(14, quiet, EAlign::Near), about[kit], {left + 212, top + 8, right - 260, top + 38});
        if (kit) button(g, {inner - 100, top + 8, inner, top + 38}, "Velocity", value(at("Velocity")) > 0, [this] { choose(at("Velocity"), value(at("Velocity")) > 0 ? 0 : 1); });
        machine(g, {left, stripsTop, inner, stripsBottom}, kit);
        g.DrawLine(edge, margin, stripsBottom + 6, right, stripsBottom + 6);
        bar(g, {left, barTop, inner, barBottom});
        grid(g, {left, gridTop, inner, gridBottom}, kit);
        g.DrawText(label(12.5f, quiet, EAlign::Near), "Based on KoniSynth by @k0n1m4k1 - https://github.com/k0n1m4k1/KoniSynth (modified), and on Mz808 by Simon Moscrop. GNU AGPL 3.0, without warranty: the source is on GitHub",
            {margin + 2, gridBottom + 12, right, gridBottom + 32});
    }

    void OnMouseDown(float x, float y, const IMouseMod &mod) override {
        for (const auto &p : pads) if (p.rect.Contains(x, y)) { strike(p.instrument, mod.S || y < p.rect.T + .3f * p.rect.H()); return; }
        if (const auto [lane, step] = cell(x, y); lane >= 0) {
            static constexpr int next[] = {2, 0, 3, 1};              // nothing, a blow, an accent, a soft one
            brush = next[plug.patterns.get(chosen()).at(lane, step)];
            paint(lane, step);
            return;
        }
        for (const auto &h : hits) if (h.rect.Contains(x, y)) {
            if (h.action) { const auto action = h.action; action(); return; }
            dragged = h.param;
            moved = 0;
            from = plug.GetParam(dragged)->GetNormalized();
            plug.BeginInformHostOfParamChangeFromUI(dragged);
            return;
        }
    }
    void OnMouseDrag(float x, float y, float, float dY, const IMouseMod &mod) override {
        if (dragged >= 0) {
            moved -= dY / (mod.S ? 900 : 180);
            plug.SendParameterValueFromUI(dragged, stepped(dragged, from + moved));
        } else if (brush >= 0) if (const auto [lane, step] = cell(x, y); lane >= 0) paint(lane, step);
    }
    void OnMouseUp(float, float, const IMouseMod &) override {
        if (std::exchange(brush, -1) >= 0) saved();
        if (dragged >= 0) plug.EndInformHostOfParamChangeFromUI(std::exchange(dragged, -1));
    }
    void OnMouseDblClick(float x, float y, const IMouseMod &mod) override {
        for (const auto &h : hits) if (!h.action && h.rect.Contains(x, y)) { choose(h.param, plug.GetParam(h.param)->GetDefault()); return; }
        OnMouseDown(x, y, mod);
        OnMouseUp(x, y, mod);
    }
    void OnMouseWheel(float x, float y, const IMouseMod &, float d) override {
        for (const auto &h : hits) if (!h.action && h.rect.Contains(x, y)) {
            const auto &p = *plug.GetParam(h.param);
            const double notch = std::max(control(h.param).step / p.GetRange(), .01);
            choose(h.param, p.FromNormalized(stepped(h.param, p.GetNormalized() + (d > 0 ? notch : -notch))));
            return;
        }
    }
    void OnPopupMenuSelection(IPopupMenu *selected, int) override { if (auto *item = selected ? selected->GetChosenItem() : nullptr) if (picked) picked(item->GetTag()); }

private:
    struct Hit { IRECT rect; int param; std::function<void()> action; };                 // a knob, or a button when it has an action
    struct Pad { IRECT rect; int instrument; };
    static constexpr float levelRow = 24, lampRow = 17, row = 19, names = 92;
    FaustKickback &plug;
    std::vector<Hit> hits;
    std::vector<Pad> pads;
    IPopupMenu values;
    std::function<void(int)> picked;
    int dragged = -1, brush = -1, lights[faustkick::Kick::padCount]{};
    double from = 0, moved = 0;
    IRECT cells;                                         // the steps of the lanes

    static int at(const std::string &name) { static std::map<std::string, int> all; const auto found = all.find(name); return found != all.end() ? found->second : all[name] = FaustKickback::param(name); }
    static const faustkick::Control &control(int param) { return FaustKickback::control(param); }
    double value(int param) const { return plug.value(param); }
    int chosen() const { return std::clamp(int(value(at("Pattern"))) - 1, 0, faustkick::patternCount - 1); }

    // ---- The parameters. `x` is what the host has: a menu counts from 0
    void choose(int param, double x) {
        plug.BeginInformHostOfParamChangeFromUI(param);
        plug.SendParameterValueFromUI(param, plug.GetParam(param)->ToNormalized(x));
        plug.EndInformHostOfParamChangeFromUI(param);
    }
    // The rhythms are not parameters: a parameter that is sent again tells the host that there is something to save
    void saved() { const int param = at("Pattern"); choose(param, plug.GetParam(param)->Value()); }
    double stepped(int param, double normalized) const {
        const auto &p = *plug.GetParam(param);
        const double x = p.FromNormalized(std::clamp(normalized, 0., 1.)), step = control(param).step;
        return p.ToNormalized(std::clamp(p.GetMin() + std::round((x - p.GetMin()) / step) * step, p.GetMin(), p.GetMax()));
    }
    std::string number(int param) const {
        const auto &c = control(param);
        const double x = value(param);
        char text[40];
        std::snprintf(text, sizeof text, "%.*f%s%s", c.step >= 1 || std::abs(x) >= 100 || c.name == "Swing" ? 0 : c.name == "Decay" ? 2 : 1, x, c.unit.empty() ? "" : " ", c.unit.c_str());
        return text;
    }

    // ---- What the panels are made of
    void button(IGraphics &g, IRECT r, const char *text, bool on, std::function<void()> action) {
        using namespace look;
        g.FillRoundRect(on ? glow : well, r, 6);
        g.DrawRoundRect(on ? glow : edge, r, 6);
        g.DrawText(label(14, on ? ink : paper), text, r);
        hits.push_back({r, -1, std::move(action)});
    }
    void menu(IGraphics &g, IRECT r, const char *text, std::function<void(IPopupMenu &)> fill, std::function<void(int)> choice) {
        using namespace look;
        g.FillRoundRect(well, r, 6);
        g.DrawRoundRect(edge, r, 6);
        g.DrawText(label(14, paper, EAlign::Near), text, {r.L + 10, r.T, r.R - 20, r.B});
        g.FillTriangle(quiet, r.R - 17, r.MH() - 2.5f, r.R - 8, r.MH() - 2.5f, r.R - 12.5f, r.MH() + 3.5f);
        hits.push_back({r, -1, [this, r, fill = std::move(fill), choice = std::move(choice)] {
            picked = choice;
            values.Clear();
            fill(values);
            GetUI()->CreatePopupMenu(*this, values, r);
        }});
    }
    static void item(IPopupMenu &m, const std::string &text, int tag, bool on) { m.AddItem(new IPopupMenu::Item(text.c_str(), on ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags, tag)); }
    void knob(IGraphics &g, float x, float y, int param, const char *name, float size = 15) {
        using namespace look;
        const auto &p = *plug.GetParam(param);
        const float cy = y + size + 3, turn = 270 * float(p.GetNormalized()) - 135, none = p.GetMin() < 0 && p.GetMax() > 0 ? 270 * float(p.ToNormalized(0)) - 135 : -135.f, a = turn * float(PI) / 180, in = .72f * size;
        g.DrawArc(edge, x, cy, size, -135, 135, nullptr, 3);
        g.DrawArc(glow, x, cy, size, std::min(turn, none), std::max(turn, none), nullptr, 3);
        g.FillCircle(cap, x, cy, in);
        g.DrawCircle(rim, x, cy, in);
        g.DrawLine(paper, x + .4f * in * std::sin(a), cy - .4f * in * std::cos(a), x + .86f * in * std::sin(a), cy - .86f * in * std::cos(a), nullptr, 2.2f);
        g.DrawText(label(13, paper), name, {x - 40, cy + size + 1, x + 40, cy + size + 16});
        g.DrawText(label(12, quiet), number(param).c_str(), {x - 40, cy + size + 15, x + 40, cy + size + 30});
        hits.push_back({{x - 38, y, x + 38, cy + size + 30}, param, nullptr});
    }

    // ---- The pads: a MIDI note for the instrument. Their top, and shift, give an accent
    void strike(int instrument, bool accent) {
        const auto &kit = faustkick::kits[int(value(at("Kit")))];
        for (int n = 0; n < 128; ++n) if (kit.notes[n] == instrument) {
            IMidiMsg m;
            m.MakeNoteOnMsg(n, accent ? 127 : 90, 0);
            plug.SendMidiMsgFromUI(m);
            return;
        }
    }
    void pad(IGraphics &g, IRECT r, int instrument, int kit) {
        using namespace look;
        const bool lit = lights[instrument] > 0;
        g.FillRoundRect(lit ? glow : plate, r, 5);
        g.DrawRoundRect(lit ? glow : edge, r, 5);
        g.DrawText(label(13, lit ? ink : paper), faustkick::kits[kit].instruments[std::size_t(instrument)], r);
        pads.push_back({r, instrument});
    }
    // In the first kit each group of knobs is a circuit, with the instruments that it makes
    void machine(IGraphics &g, IRECT r, int kit) {
        using namespace look;
        struct Circuit { const char *name; std::array<const char *, 3> knobs; std::array<int, 2> instruments; };
        static constexpr Circuit circuits[] = {{"Bass", {"Level", "Tone", "Decay"}, {0, -1}}, {"Snare", {"Level", "Tone", "Snappy"}, {1, -1}}, {"Low Tom", {"Level", "Tuning"}, {2, 3}},
            {"Mid Tom", {"Level", "Tuning"}, {4, 5}}, {"High Tom", {"Level", "Tuning"}, {6, 7}}, {"Rim", {"Level"}, {8, 9}}, {"Clap", {"Level"}, {10, 11}}, {"Cowbell", {"Level"}, {12, -1}},
            {"Cymbal", {"Level", "Tone", "Decay"}, {13, -1}}, {"Open Hat", {"Level", "Decay"}, {14, -1}}, {"Closed Hat", {"Level"}, {15, -1}}};
        const float slot = (r.W() + 5) / 12, each = 65;
        if (kit == 0) {
            float x = r.L;
            for (const auto &c : circuits) {
                const IRECT s{x, r.T, x + slot - 5, r.B}, place{s.L + 4, s.B - 82, s.R - 4, s.B - 4};
                g.FillRoundRect(well, s, 7);
                for (std::size_t i = 0; i < 3 && c.knobs[i]; ++i) knob(g, s.MW(), s.T + 4 + each * float(i), at(std::string(c.name) + " " + c.knobs[i]), c.knobs[i]);
                if (c.instruments[1] < 0) pad(g, place, c.instruments[0], kit);
                else { pad(g, {place.L, place.T, place.R, place.MH() - 2}, c.instruments[0], kit); pad(g, {place.L, place.MH() + 2, place.R, place.B}, c.instruments[1], kit); }
                x += slot;
            }
        } else {
            const IRECT s{r.L, r.T, r.L + 3 * slot - 5, r.B}, all{r.L + 3 * slot, r.T, r.L + 11 * slot - 5, r.B};
            g.FillRoundRect(well, s, 7);
            int i = 0;
            for (const char *name : {"Tune", "Decay", "Tone", "Snappy"}) { knob(g, s.L + s.W() * (i % 2 ? .72f : .28f), s.T + 34 + 118.f * float(i / 2), at(name), name, 24); ++i; }
            g.FillRoundRect(well, all, 7);
            const float w = (all.W() - 4) / 5, h = (all.H() - 4) / 3;
            for (int n = 0; n < 15; ++n) { const float x = all.L + 4 + w * float(n % 5), y = all.T + 4 + h * float(n / 5); pad(g, {x, y, x + w - 4, y + h - 4}, n, kit); }
        }
        // What goes out
        const IRECT o{r.R - slot + 5, r.T, r.R, r.B}, meter{o.MW() - 6, o.T + 82, o.MW() + 6, o.B - 12};
        g.FillRoundRect(well, o, 7);
        knob(g, o.MW(), o.T + 4, at(kit ? "Gain" : "Volume"), "Volume");
        const float peak = plug.display.peak, up = std::clamp(1.f + std::log10(peak + 1e-9f) / 2.5f, 0.f, 1.f);      // over 50 dB
        g.FillRoundRect(plate, meter, 3);
        if (up > .01f) g.FillRect(peak > .98f ? hot : glow, {meter.L, meter.B - up * meter.H(), meter.R, meter.B});
    }

    // ---- What plays, and what is done to it
    void bar(IGraphics &g, IRECT r) {
        using namespace look;
        const float y = r.MH();
        const bool on = value(at("Sequencer")) > 0;
        button(g, {r.L, y - 20, r.L + 96, y + 20}, FaustKickback::alone ? (on ? "Stop" : "Play") : "With host", on, [this, on] { choose(at("Sequencer"), !on); });
        const auto text = [&](float x, const char *t) { g.DrawText(label(13, quiet, EAlign::Near), t, {x, y - 10, x + 60, y + 10}); };
        const int pattern = chosen(), over = int(value(at("Layer")));
        const auto title = [this](int p) { return faustkick::nameOf(p) + (p >= faustkick::patternCount - faustkick::ownCount && plug.patterns.get(p).empty() ? " (empty)" : ""); };
        text(r.L + 110, "Rhythm");
        menu(g, {r.L + 158, y - 17, r.L + 302, y + 17}, title(pattern).c_str(),
            [pattern, title](IPopupMenu &m) { for (int p = 0; p < faustkick::patternCount; ++p) item(m, title(p), p, p == pattern); }, [this](int p) { choose(at("Pattern"), p); });
        text(r.L + 314, "With");
        menu(g, {r.L + 344, y - 17, r.L + 478, y + 17}, over ? title(over - 1).c_str() : "Nothing",
            [over, title](IPopupMenu &m) { item(m, "Nothing", 0, !over); for (int p = 0; p < faustkick::patternCount; ++p) item(m, title(p), p + 1, p + 1 == over); }, [this](int p) { choose(at("Layer"), p); });
        text(r.L + 490, "Steps");
        const auto change = [this](auto what) { return [this, what](auto...) { auto p = plug.patterns.get(chosen()); what(p); plug.patterns.put(chosen(), p); saved(); }; };
        const int size = plug.patterns.get(pattern).size;
        menu(g, {r.L + 526, y - 17, r.L + 646, y + 17}, faustkick::sizes[size].name,
            [size](IPopupMenu &m) { for (int i = 0; i < int(std::size(faustkick::sizes)); ++i) item(m, faustkick::sizes[i].name, i, i == size); },
            [this](int i) {
                const auto old = plug.patterns.get(chosen());
                faustkick::Pattern made;
                made.size = i;
                for (int l = 0; l < faustkick::laneCount; ++l) for (int s = 0; s < made.length(); ++s) made.put(l, s, old.at(l, s % old.length()));
                plug.patterns.put(chosen(), made);
                saved();
            });
        button(g, {r.L + 658, y - 17, r.L + 718, y + 17}, "Clear", false, change([](faustkick::Pattern &p) { p.lanes = {}; }));
        button(g, {r.L + 724, y - 17, r.L + 796, y + 17}, "Restore", false, change([pattern](faustkick::Pattern &p) { p = faustkick::firstOf(pattern); }));
        knob(g, r.R - 40, r.T, at("Accent"), "Accent");
        knob(g, r.R - 116, r.T, at("Swing"), "Swing");
        if constexpr (FaustKickback::alone) knob(g, r.R - 192, r.T, at("Tempo"), "Tempo");
        else {
            char tempo[40];
            std::snprintf(tempo, sizeof tempo, "%.1f bpm", double(plug.display.tempo));
            g.DrawText(label(14, paper), tempo, {r.R - 242, y - 18, r.R - 152, y});
            g.DrawText(label(12, quiet), "from the host", {r.R - 242, y, r.R - 152, y + 16});
        }
    }

    // ---- The steps: a line for each lane, that is another instrument in each kit
    std::pair<int, int> cell(float x, float y) const {
        if (!cells.Contains(x, y)) return {-1, 0};
        return {std::clamp(int((y - cells.T) / row), 0, faustkick::laneCount - 1), std::clamp(int((x - cells.L) / cells.W() * float(plug.patterns.get(chosen()).length())), 0, faustkick::stepCount - 1)};
    }
    void paint(int lane, int step) {
        auto p = plug.patterns.get(chosen());
        if (p.at(lane, step) == brush) return;
        p.put(lane, step, brush);
        plug.patterns.put(chosen(), p);
    }
    void grid(IGraphics &g, IRECT r, int kit) {
        using namespace look;
        static constexpr const char *lines[] = {"Bass", "Snare", "Rim", "Clap", "Closed hat", "Open hat", "Cymbal", "Cowbell", "Low tom", "High tom", "Conga", "Maracas", "Claves", "Tambourine", "Guiro"};
        const auto pattern = plug.patterns.get(chosen());
        const auto &k = faustkick::kits[kit];
        const int length = pattern.length(), now = plug.display.step;
        cells = {r.L + names, r.T + levelRow + lampRow, r.R, r.B};
        const float w = cells.W() / float(length), gap = length > 16 ? 2.f : 3.f;
        for (int s = 0; s < length; ++s) {
            const float x = cells.L + w * float(s), b = (w - gap) / faustkick::Kick::bins;
            const bool here = s == now;
            for (int i = 0; i < faustkick::Kick::bins; ++i) {
                const float up = std::max(1.f, std::pow(std::min(1.f, plug.display.levels[faustkick::Kick::bins * s + i].load()), .6f) * (levelRow - 2));
                g.FillRect(here ? glow : trace, {x + b * float(i), r.T + levelRow - up, x + b * float(i + 1), r.T + levelRow});
            }
            const IRECT lamp{x, r.T + levelRow + 2, x + w - gap, cells.T - 2};
            if (here) g.FillRoundRect(glow, lamp, 3);
            if (s % pattern.division() == 0) g.DrawText(label(12, here ? ink : quiet), std::to_string(s / pattern.division() + 1).c_str(), lamp);
        }
        for (int l = 0; l < faustkick::laneCount; ++l) {
            const int instrument = k.lanes[l];
            const bool none = instrument < 0, again = !none && std::find(k.lanes + l + 1, k.lanes + faustkick::laneCount, instrument) != k.lanes + faustkick::laneCount;       // the cymbal of the kit 78 is also its open hat
            const float y = cells.T + row * float(l);
            const IRECT name{r.L, y, cells.L - 4, y + row};
            g.DrawText(label(13, none ? dim : lights[std::max(0, instrument)] > 0 ? glow : paper, EAlign::Near), none || again ? lines[l] : k.instruments[std::size_t(instrument)], name);
            if (!none) hits.push_back({name, -1, [this, instrument] { strike(instrument, false); }});
            for (int s = 0; s < length; ++s) {
                const IRECT c{cells.L + w * float(s), y, cells.L + w * float(s + 1) - gap, y + row - 2.5f};
                const int v = pattern.at(l, s);
                g.FillRoundRect(s % pattern.division() ? well : beat, c, 2.5f);
                if (v) g.FillRoundRect((s == now ? paper : v == 3 ? hot : v == 2 ? glow : soft).WithOpacity(none ? .3f : 1.f), {c.L, v == 3 ? c.T : v == 2 ? c.T + 4 : c.T + 9, c.R, c.B}, 2.5f);
                else if (s == now) g.DrawRoundRect(IColor(60, 255, 255, 255), c, 2.5f);
            }
        }
    }
};

inline void layoutKick(IGraphics &g, FaustKickback &plug) {
    g.LoadFont("Roboto-Regular", ROBOTO_FN);
    g.AttachCornerResizer(EUIResizerMode::Scale, false);
    g.AttachPanelBackground(look::night);
    g.EnableMouseOver(true);
    g.AttachControl(new KickView({0, 0, PLUG_WIDTH, PLUG_HEIGHT}, plug));
}
