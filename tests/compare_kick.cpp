// The engine of the plugin against the JSFX, on the passage of tests/web_parity.mjs.
//   compare_kick jsfx.f64 WORST_DB RATE FRAMES MOVE...      the moves that `web_parity.mjs moves` writes: FRAME:STATUS:D1:D2, FRAME:CONTROL=VALUE
#include <chrono>
#include <cstdio>
#include "../plugin/KickHost.h"

int main(int argc, char **argv) {
    using namespace faustkick;
    int bad = 0;
    for (const auto &r : rhythms) bad += !read(r.text) || write(*read(r.text)) != r.text;
    for (const char *text : {"", "15/4", "16/4 BD:x", "16/4 XX:................", "16/4 BD:x..............z", "16/4 BD", "16/4 "}) bad += read(text).has_value();
    if (bad) return std::fprintf(stderr, "the text of a rhythm is not read as it is written\n"), 1;

    const double worst = std::atof(argv[2]);
    const int rate = std::atoi(argv[3]), frames = std::atoi(argv[4]), block = 128;
    std::vector<double> theirs(2 * std::size_t(frames), 0.), left(std::size_t(frames), 0.), right(left);
    std::FILE *f = std::fopen(argv[1], "rb");
    if (!f || std::fread(theirs.data(), 8, theirs.size(), f) != theirs.size()) return std::fprintf(stderr, "cannot read %s\n", argv[1]), 2;
    std::fclose(f);
    Kick kick;
    kick.prepare(rate);
    const auto start = std::chrono::steady_clock::now();
    int next = 5;
    for (int t = 0; t < frames; t += block) {
        for (; next < argc && std::atoi(argv[next]) <= t; ++next) {
            int at, status, a, b;
            const char *name = std::strchr(argv[next], ':') + 1, *equal = std::strchr(name, '=');
            if (equal) kick.set(kick.place(std::string(name, equal)), std::atof(equal + 1));
            else if (std::sscanf(argv[next], "%d:%d:%d:%d", &at, &status, &a, &b) == 4) kick.midi(status, a, b);
        }
        kick.render(left.data() + t, right.data() + t, block);
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    double gap = 0, peak = 0, difference = 0, energy = 0;
    for (std::size_t i = 0; i < theirs.size(); ++i) {
        const double x = theirs[i], d = x - (i % 2 ? right : left)[i / 2];
        gap = std::max(gap, std::abs(d)); peak = std::max(peak, std::abs(x)); difference += d * d; energy += x * x;
    }
    const double db = 20 * std::log10(gap / peak);
    std::printf("the plugin against the JSFX: worst difference %.1f dB under the peak (rms %.1f dB), %.1f %% of real time\n", db, 10 * std::log10(difference / energy), 100 * seconds * rate / frames);
    return db <= worst ? 0 : 1;
}
