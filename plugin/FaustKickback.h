#pragma once
#include "IPlug_include_in_plug_hdr.h"
#include "KickHost.h"

// The parameters are the controls of the Faust program that a player moves, and what plays: the rhythm and the one over it. The steps of
// the rhythms are not parameters: they are saved with the state of the plugin.
class FaustKickback final : public iplug::Plugin {
public:
#ifdef APP_API
    static constexpr bool alone = true;                  // no host: the application has its tempo, and plays when it is asked to
#else
    static constexpr bool alone = false;
#endif
    // What the audio thread shows to the interface, and what it is asked for besides MIDI and the rhythms.
    struct Display {
        std::atomic<unsigned> struck{0};                 // a bit for each instrument
        std::atomic<float> levels[faustkick::Kick::bins * faustkick::stepCount]{};       // of the sound, over the steps
        std::atomic<float> peak{0}, tempo{120};
        std::atomic<int> step{-1};
        std::atomic<bool> panic{false};
    };

    explicit FaustKickback(const iplug::InstanceInfo &info);
    bool SerializeState(iplug::IByteChunk &chunk) const override;
    int UnserializeState(const iplug::IByteChunk &chunk, int startPos) override;
#if IPLUG_DSP
    void ProcessBlock(iplug::sample **in, iplug::sample **out, int frames) override;
    void ProcessMidiMsg(const iplug::IMidiMsg &msg) override;
    void OnReset() override;
    void OnIdle() override;
#endif
    // The description of the controls, that does not change, and the ones that are parameters, in their order
    static const faustkick::Kick &model() { static const faustkick::Kick kick; return kick; }
    static const std::vector<int> &shown();
    static const faustkick::Control &control(int param) { return model().controls[std::size_t(shown()[std::size_t(param)])]; }
    static int param(const std::string &name);
    // The value of a control: a parameter that is a menu counts its choices from 0
    double value(int param) const { const auto &c = control(param); return GetParam(param)->Value() + (c.menu.empty() ? 0 : c.lowest); }
    Display display;
    faustkick::Patterns patterns;

private:
    faustkick::Kick kick;
    std::vector<std::atomic<bool>> moved;                // by a controller: the host does not know yet
    std::array<iplug::IMidiMsg, 2048> events{};
    int eventCount = 0;
};
