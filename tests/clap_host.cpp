// The CLAP plugin as a host sees it: loaded, given notes, a transport that runs and that jumps, controllers that its parameters have
// to follow, and a state to save and to load, then closed.
//   clap_host FaustKickback.clap/Contents/MacOS/FaustKickback [bundle path]
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <tuple>
#include <vector>
#include "clap/clap.h"

static const void *extension(const clap_host_t *, const char *) { return nullptr; }
static void nothing(const clap_host_t *) {}
static const clap_host_t host{CLAP_VERSION, nullptr, "test", "Grame", "", "1", extension, nothing, nothing, nothing};
static int failures = 0;
static void check(bool good, const char *what) { std::printf("%s %s\n", good ? "ok  " : "FAIL", what); failures += !good; }

union Event { clap_event_header_t header; clap_event_midi_t midi; clap_event_param_value_t param; };

struct Instance {
    const clap_plugin_t *plugin;
    const clap_plugin_params_t *params;
    const clap_plugin_state_t *state;
    std::vector<Event> events;
    std::vector<float> left, right;
    double rate = 48000, beat = 0, tempo = 120;
    bool playing = false;

    Instance(const clap_plugin_factory_t *factory, const char *id) : plugin(factory->create_plugin(factory, &host, id)) {
        plugin->init(plugin);
        params = static_cast<const clap_plugin_params_t *>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
        state = static_cast<const clap_plugin_state_t *>(plugin->get_extension(plugin, CLAP_EXT_STATE));
    }
    ~Instance() { plugin->destroy(plugin); }
    void open(double r) { rate = r; plugin->activate(plugin, rate, 1, 512); plugin->start_processing(plugin); }
    void close() { plugin->stop_processing(plugin); plugin->deactivate(plugin); }
    void midi(int status, int a, int b, int at = 0) {
        Event e{};
        e.midi.header = {sizeof e.midi, std::uint32_t(at), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0};
        e.midi.data[0] = std::uint8_t(status); e.midi.data[1] = std::uint8_t(a); e.midi.data[2] = std::uint8_t(b);
        events.push_back(e);
    }
    clap_param_info_t info(const char *name) const {
        clap_param_info_t about{};
        for (std::uint32_t i = 0; i < params->count(plugin); ++i) if (params->get_info(plugin, i, &about) && !std::strcmp(about.name, name)) return about;
        std::printf("no parameter %s\n", name);
        ++failures;
        return about;
    }
    double get(const char *name) const { double value = -1; params->get_value(plugin, info(name).id, &value); return value; }
    // What this format gives to a parameter: a place from 0 to 1, or the number of a choice
    void set(const char *name, double value) {
        const auto about = info(name);
        Event e{};
        e.param.header = {sizeof e.param, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
        e.param.param_id = about.id; e.param.cookie = about.cookie; e.param.note_id = -1; e.param.port_index = e.param.channel = e.param.key = -1; e.param.value = value;
        events.push_back(e);
    }
    // The next seconds of the left output
    std::vector<double> play(double seconds) {
        std::vector<double> sound;
        while (double(sound.size()) < seconds * rate) {
            const std::uint32_t n = 441;
            left.assign(n, 0); right.assign(n, 0);
            clap_event_transport_t time{};
            time.header = {sizeof time, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_TRANSPORT, 0};
            time.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | (playing ? CLAP_TRANSPORT_IS_PLAYING : 0);
            time.tempo = tempo;
            time.song_pos_beats = clap_beattime(std::llround(beat * double(CLAP_BEATTIME_FACTOR)));
            clap_input_events_t in{&events, [](const clap_input_events_t *l) { return std::uint32_t(static_cast<std::vector<Event> *>(l->ctx)->size()); },
                [](const clap_input_events_t *l, std::uint32_t i) -> const clap_event_header_t * { return &(*static_cast<std::vector<Event> *>(l->ctx))[i].header; }};
            clap_output_events_t out{nullptr, [](const clap_output_events_t *, const clap_event_header_t *) { return true; }};
            float *channels[] = {left.data(), right.data()};
            clap_audio_buffer_t buffer{channels, nullptr, 2, 0, 0};
            clap_process_t process{0, n, &time, nullptr, &buffer, 0, 1, &in, &out};
            plugin->process(plugin, &process);
            events.clear();
            if (playing) beat += n / rate * tempo / 60;
            for (std::uint32_t i = 0; i < n; ++i) { sound.push_back(left[i]); if (!std::isfinite(left[i]) || left[i] != right[i]) ++failures; }
        }
        return sound;
    }
    std::string save() const {
        std::string bytes;
        clap_ostream_t to{&bytes, [](const clap_ostream_t *s, const void *data, std::uint64_t size) { static_cast<std::string *>(s->ctx)->append(static_cast<const char *>(data), size); return std::int64_t(size); }};
        return state->save(plugin, &to) ? bytes : "";
    }
    bool load(const std::string &bytes) const {
        std::pair<const std::string *, std::size_t> at{&bytes, 0};
        clap_istream_t from{&at, [](const clap_istream_t *s, void *data, std::uint64_t size) {
            auto &[text, done] = *static_cast<std::pair<const std::string *, std::size_t> *>(s->ctx);
            const auto n = std::min<std::size_t>(size, text->size() - done);
            std::memcpy(data, text->data() + done, n);
            done += n;
            return std::int64_t(n);
        }};
        return state->load(plugin, &from);
    }
};
static double peak(const std::vector<double> &x, double from = 0, double to = 1) {
    double most = 0;
    for (std::size_t i = std::size_t(from * double(x.size())); i < std::size_t(to * double(x.size())); ++i) most = std::max(most, std::abs(x[i]));
    return most;
}
// The steps of a sound that starts with one of them: which ones are heard
static std::string steps(const std::vector<double> &x, double each) {
    std::string heard;
    for (int s = 0; (s + 1) * each <= double(x.size()); ++s) heard += peak(x, s * each / double(x.size()), (s + .4) * each / double(x.size())) > .02 ? 'x' : '-';
    return heard;
}

int main(int argc, char **argv) {
    void *library = dlopen(argv[1], RTLD_NOW);
    if (!library) return std::fprintf(stderr, "%s\n", dlerror()), 1;
    const auto *entry = static_cast<const clap_plugin_entry_t *>(dlsym(library, "clap_entry"));
    if (!entry || !entry->init(argc > 2 ? argv[2] : argv[1])) return std::fprintf(stderr, "no entry\n"), 1;
    const auto *factory = static_cast<const clap_plugin_factory_t *>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    const auto *about = factory->get_plugin_descriptor(factory, 0);
    char line[200];
    {
        Instance kick(factory, about->id);
        std::string features;
        for (const char *const *f = about->features; f && *f; ++f) features += std::string(" ") + *f;
        std::printf("%s %s, %u parameters,%s\n", about->name, about->version, kick.params->count(kick.plugin), features.c_str());
        for (const double rate : {44100., 48000., 96000.}) for (int kit = 0; kit < 3; ++kit) {
            kick.open(rate);
            kick.set("Kit", kit);
            kick.play(.01);
            kick.midi(0x99, 36, 80, 10); kick.midi(0x99, 38, 110, 300);
            const double loud = peak(kick.play(.5));
            const double after = peak(kick.play(4), .9);
            std::snprintf(line, sizeof line, "%.0f Hz, kit %d: a bass drum and a snare peak at %.3f, then %.1e", rate, kit, loud, after);
            check(loud > .1 && loud < 2 && after < 1e-3, line);
            kick.close();
        }
    }
    // A rhythm of our own, short rims, by the state: the first one, with the same length of text
    std::string ours;
    {
        Instance kick(factory, about->id);
        kick.open(48000);
        kick.play(.01);
        ours = kick.save();
        const std::string first = "16/4 BD:x.......x.x..... SD:....X.......X... CH:x.x.x.x.x.x.x.x.", rims = "16/4 BD:................ SD:................ RS:x..x....x.xx.x..";
        const auto at = ours.find(first);
        check(at != std::string::npos && first.size() == rims.size(), "the rhythms are in the state");
        if (at != std::string::npos) ours.replace(at, rims.size(), rims);
        kick.close();
    }
    {
        // The transport of the host
        Instance kick(factory, about->id);
        const double each = 48000 * 15 / 125.;
        kick.tempo = 125;
        kick.open(48000);
        check(kick.load(ours), "a state is loaded");
        kick.playing = true;
        check(peak(kick.play(.5)) < 1e-6, "silent as long as the sequencer is off");
        kick.playing = false;
        kick.set("Sequencer", 1);
        check(peak(kick.play(.5)) < 1e-6, "silent as long as the host does not play");
        kick.beat = 0; kick.playing = true;
        const auto first = steps(kick.play(16.05 * each / 48000), each);
        std::snprintf(line, sizeof line, "the rhythm with the host: %s", first.c_str());
        check(first.substr(0, 16) == "x--x----x-xx-x--", line);
        kick.playing = false;
        check(peak(kick.play(1.5), .8) < 1e-3, "it stops with the host");
        kick.beat = 11 / 4. + 16; kick.playing = true;     // the twelfth step of the fifth bar
        const auto jumped = steps(kick.play(8.05 * each / 48000), each);
        std::snprintf(line, sizeof line, "from the step 12 of another bar: %s", jumped.c_str());
        check(jumped.substr(0, 8) == "x-x--x--", line);
        kick.beat = 0;                                       // a loop of the host, while it plays
        const auto looped = steps(kick.play(6.05 * each / 48000), each);
        std::snprintf(line, sizeof line, "after a jump while it plays: %s", looped.c_str());
        check(looped.substr(0, 6) == "x--x--", line);
        kick.close();
    }
    {
        // Controllers, then the state: the parameters and the rhythms
        Instance kick(factory, about->id), other(factory, about->id);
        kick.open(48000);
        kick.load(ours);
        for (const auto &[status, a, b] : {std::tuple{0xb0, 17, 127}, {0xb1, 16, 0}, {0xb0, 104, 127}, {0xb0, 7, 0}, {0xc0, 6, 0}}) kick.midi(status, a, b);
        kick.play(.05);
        bool good = true;
        for (const auto &[name, wanted] : {std::pair{"Bass Decay", 1.}, {"Bass Tone", 0.}, {"Open Hat Decay", 1.}, {"Volume", 0.}, {"Pattern", 6.}}) if (std::abs(kick.get(name) - wanted) > 1e-3) {
            std::printf("%s is %g and not %g\n", name, kick.get(name), wanted);
            good = false;
        }
        check(good, "the controllers and the program change move the parameters");
        kick.close();
        const std::string saved = kick.save();
        other.open(48000);
        check(other.load(saved) && std::abs(other.get("Bass Decay") - 1) < 1e-3 && other.get("Pattern") == 6, "another instance loads the state");
        other.play(.05);
        check(other.save() == saved, "and saves the same one");
        other.set("Volume", .7); other.set("Sequencer", 1); other.set("Pattern", 0); other.play(.05); other.beat = 0; other.playing = true;
        const auto heard = steps(other.play(.65), 48000 * 15 / 120.);
        std::snprintf(line, sizeof line, "the rhythm of the state plays: %s", heard.c_str());
        check(heard.substr(0, 5) == "x--x-", line);
        other.load(saved.substr(0, 40));
        check(peak(other.play(1)) > .05, "a state that is cut does not stop it");
        other.close();
    }
    entry->deinit();
    std::printf(failures ? "FAILED\n" : "ok\n");
    return failures ? 1 : 0;
}
