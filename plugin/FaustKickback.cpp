#include "FaustKickback.h"
#include "IPlug_include_in_plug_src.h"
#if IPLUG_EDITOR
#include "KickView.h"
#endif

const std::vector<int> &FaustKickback::shown() {
    static const std::vector<int> all = [] {
        std::vector<int> list;
        for (int i = 0; i < int(model().controls.size()); ++i) if (alone || i != model().tempo) list.push_back(i);     // the tempo is the one of the host
        return list;
    }();
    return all;
}
int FaustKickback::param(const std::string &name) {
    const auto &all = shown();
    return int(std::find(all.begin(), all.end(), model().place(name)) - all.begin());
}

FaustKickback::FaustKickback(const InstanceInfo &info) : iplug::Plugin(info, MakeConfig(int(shown().size()), 1)), moved(shown().size()) {
    for (int i = 0; i < NParams(); ++i) {
        const auto &c = control(i);
        auto &p = *GetParam(i);
        const char *name = c.name.c_str(), *part = c.part.c_str(), *unit = c.unit.c_str();
        // The volume of the original is made for the headroom of a host: some rhythms go over the full scale of a sound card
        const double first = alone && c.name == "Volume" ? 5 : c.first;
        if (c.menu.empty()) { p.InitDouble(name, first, c.lowest, c.highest, c.step, unit, 0, part); continue; }
        p.InitEnum(name, int(c.first - c.lowest), int(c.menu.size()), "", 0, part);
        for (std::size_t x = 0; x < c.menu.size(); ++x) p.SetDisplayText(double(x), c.menu[x].c_str());
    }
    kick.levels = display.levels;
#if IPLUG_EDITOR
    mMakeGraphicsFunc = [&] { return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT)); };
    mLayoutFunc = [&](IGraphics *g) { layoutKick(*g, *this); };
#endif
}

// The rhythms as text, then the parameters
bool FaustKickback::SerializeState(IByteChunk &chunk) const {
    for (int p = 0; p < faustkick::patternCount; ++p) if (!chunk.PutStr(faustkick::write(patterns.get(p)).c_str())) return false;
    return SerializeParams(chunk);
}
int FaustKickback::UnserializeState(const IByteChunk &chunk, int at) {
    for (int p = 0; p < faustkick::patternCount && at >= 0; ++p) {
        WDL_String text;
        at = chunk.GetStr(text, at);
        if (at < 0) break;
        if (const auto pattern = faustkick::read(text.Get())) patterns.put(p, *pattern);
    }
    return at < 0 ? at : UnserializeParams(chunk, at);
}

#if IPLUG_DSP
void FaustKickback::OnReset() {
    kick.prepare(GetSampleRate());
    patterns.edited = true;
    eventCount = 0;
}

void FaustKickback::ProcessMidiMsg(const IMidiMsg &msg) {
    if (eventCount < int(events.size())) events[std::size_t(eventCount++)] = msg;
    else display.panic = true;
}

void FaustKickback::ProcessBlock(sample **, sample **out, int frames) {
    using namespace faustkick;
    if (patterns.edited.exchange(false)) for (int p = 0; p < patternCount; ++p) kick.edit(p, patterns.get(p));
    for (int i = 0; i < NParams(); ++i) if (const int c = shown()[std::size_t(i)]; value(i) != kick.value(c)) kick.set(c, value(i));
    if constexpr (!alone) {
        // The tempo of the host, and its place when it runs: the Faust program jumps to it when it is not there
        if (const double tempo = GetTempo(); tempo > 0 && tempo != kick.value(kick.tempo)) kick.set(kick.tempo, tempo);
        kick.transport(GetTransportIsRunning(), GetPPQPos());
    }
    if (display.panic.exchange(false)) { kick.allOff(); eventCount = 0; }
    int cursor = 0;
    for (int e = 0; e < eventCount; ++e) {
        const auto &m = events[std::size_t(e)];
        const int at = std::clamp(m.mOffset, cursor, frames);
        kick.render(out[0] + cursor, out[1] + cursor, at - cursor);
        cursor = at;
        kick.midi(m.mStatus, m.mData1 & 127, m.mData2 & 127);
    }
    kick.render(out[0] + cursor, out[1] + cursor, frames - cursor);
    if (eventCount) for (int i = 0; i < NParams(); ++i) if (const int c = shown()[std::size_t(i)]; std::exchange(kick.moved[std::size_t(c)], char(0))) {
        GetParam(i)->Set(kick.value(c) - (control(i).menu.empty() ? 0 : control(i).lowest));
        moved[std::size_t(i)] = true;
    }
    eventCount = 0;

    display.struck |= std::exchange(kick.struck, 0u);
    display.step = kick.shown();
    display.tempo = float(kick.value(kick.tempo));
    float peak = display.peak.load() * .9f;
    for (int i = 0; i < frames; ++i) peak = std::max(peak, float(std::abs(out[0][i])));
    display.peak = peak;
}

void FaustKickback::OnIdle() {                           // not on the audio thread: tells the host what MIDI moved
    for (int i = 0; i < NParams(); ++i) if (moved[std::size_t(i)].exchange(false)) {
        BeginInformHostOfParamChangeFromUI(i);
        SendParameterValueFromUI(i, GetParam(i)->GetNormalized());
        EndInformHostOfParamChangeFromUI(i);
    }
}
#endif
