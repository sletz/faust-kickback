// The patterns, as in web/patterns.js: a number of steps, the steps of a beat, and for each lane the strength of its steps: 0, 1 for a
// soft blow, 2 for a normal one and 3 for an accent. Their text has only the lanes that play: "16/4 BD:x.......x.x..... SD:....X.......X..."
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <optional>
#include <string>
#include "Rhythms.h"

namespace faustkick {

constexpr int laneCount = 15, stepCount = 32, ownCount = 8, patternCount = int(std::size(rhythms)) + ownCount;
struct Size { int length, division; const char *text, *name; };          // steps, and steps of a beat
constexpr Size sizes[] = {{16, 4, "16/4", "16"}, {32, 4, "32/4", "32"}, {12, 4, "12/4", "12, by four"}, {12, 3, "12/3", "12, by three"}};
constexpr const char *marks = ".oxX";

struct Pattern {
    int size = 0;                                        // in `sizes`
    std::array<std::uint64_t, laneCount> lanes{};        // two bits for each step
    int length() const { return sizes[size].length; }
    int division() const { return sizes[size].division; }
    int at(int lane, int step) const { return int(lanes[std::size_t(lane)] >> (2 * step) & 3); }
    void put(int lane, int step, int value) { auto &l = lanes[std::size_t(lane)]; l = (l & ~(std::uint64_t(3) << (2 * step))) | std::uint64_t(value) << (2 * step); }
    bool empty() const { for (const auto l : lanes) if (l) return false; return true; }
};

inline std::string write(const Pattern &p) {
    std::string text = sizes[p.size].text;
    for (int lane = 0; lane < laneCount; ++lane) if (p.lanes[std::size_t(lane)]) {
        text += std::string(" ") + laneNames[lane] + ":";
        for (int s = 0; s < p.length(); ++s) text += marks[p.at(lane, s)];
    }
    return text;
}
inline std::optional<Pattern> read(const std::string &text) {
    Pattern p;
    const auto is = [&text](std::size_t at, std::size_t n, const char *word) { return n == std::strlen(word) && !text.compare(at, n, word); };
    std::size_t end = std::min(text.find(' '), text.size());
    while (p.size < int(std::size(sizes)) && !is(0, end, sizes[p.size].text)) ++p.size;
    if (p.size == int(std::size(sizes))) return std::nullopt;
    while (end < text.size()) {
        const std::size_t from = end + 1, colon = text.find(':', from);
        end = std::min(text.find(' ', from), text.size());
        if (colon == std::string::npos || colon > end || int(end - colon - 1) != p.length()) return std::nullopt;
        int lane = 0;
        while (lane < laneCount && !is(from, colon - from, laneNames[lane])) ++lane;
        if (lane == laneCount) return std::nullopt;
        for (int s = 0; s < p.length(); ++s) {
            const char *mark = std::strchr(marks, text[colon + 1 + std::size_t(s)]);
            if (!mark || !*mark) return std::nullopt;
            p.put(lane, s, int(mark - marks));
        }
    }
    return p;
}
inline Pattern firstOf(int p) { return p < int(std::size(rhythms)) ? *read(rhythms[p].text) : Pattern{}; }
inline std::string nameOf(int p) { return p < int(std::size(rhythms)) ? rhythms[p].name : "User " + std::to_string(p - int(std::size(rhythms)) + 1); }

// What plays: a pattern, or two at the same time. `own`: the step of the first one in each step of the whole
struct Heard {
    int length = 16, division = 4;
    std::array<std::uint64_t, laneCount> lanes{};
    std::array<int, stepCount> own{};
    int at(int lane, int step) const { return int(lanes[std::size_t(lane)] >> (2 * step) & 3); }
};
inline Heard alone(const Pattern &p) {
    Heard h{p.length(), p.division(), p.lanes, {}};
    for (int s = 0; s < stepCount; ++s) h.own[std::size_t(s)] = s;
    return h;
}
// A bar has sixteen places: a pattern of twelve steps leaves four of them empty, and the other one does not play its steps that are there.
// Where both play, the second one is heard
inline Heard layer(const Pattern &a, const Pattern &b) {
    const Pattern *both[] = {&a, &b};
    int skipped[2], played[16], count = 0;
    for (int k = 0; k < 2; ++k) skipped[k] = both[k]->length() != 12 ? 0 : both[k]->division() == 3 ? 0x8888 : 0x330;
    for (int c = 0; c < 16; ++c) if (!((skipped[0] | skipped[1]) >> c & 1)) played[count++] = c;
    Heard h{count * (std::max(a.length(), b.length()) > 16 ? 2 : 1), std::min(a.division(), b.division()), {}, {}};
    for (int k = 0; k < 2; ++k) for (int s = 0; s < h.length; ++s) {
        const int c = played[s % count];
        int own = 0;
        for (int i = 0; i < c; ++i) own += !(skipped[k] >> i & 1);
        const int at = (s / count * (skipped[k] ? 12 : 16) + own) % both[k]->length();
        if (k == 0) h.own[std::size_t(s)] = at;
        for (int lane = 0; lane < laneCount; ++lane) if (const auto v = std::uint64_t(both[k]->at(lane, at))) {
            auto &l = h.lanes[std::size_t(lane)];
            l = (l & ~(std::uint64_t(3) << (2 * s))) | v << (2 * s);
        }
    }
    return h;
}

// The patterns that the interface writes and that the audio thread reads
struct Patterns {
    std::atomic<std::uint64_t> lanes[patternCount][laneCount]{};
    std::atomic<int> size[patternCount]{};
    std::atomic<bool> edited{true};                      // the audio thread has not read them yet

    Patterns() { for (int p = 0; p < patternCount; ++p) put(p, firstOf(p)); }
    Pattern get(int p) const { Pattern all; all.size = size[p]; for (std::size_t l = 0; l < laneCount; ++l) all.lanes[l] = lanes[p][l]; return all; }
    void put(int p, const Pattern &all) { size[p] = all.size; for (std::size_t l = 0; l < laneCount; ++l) lanes[p][l] = all.lanes[l]; edited = true; }
};

} // namespace faustkick
