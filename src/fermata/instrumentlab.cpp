// SPDX-License-Identifier: GPL-3.0-only
#include "instrumentlab.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <tuple>

using namespace mu::fermata;

std::vector<int> InstrumentLab::tuning(Instrument instrument, int bassStrings)
{
    switch (instrument) {
    case Instrument::Guitar: return { 40, 45, 50, 55, 59, 64 };
    case Instrument::Bass:
        if (bassStrings == 6) { return { 23, 28, 33, 38, 43, 48 }; }
        if (bassStrings == 5) { return { 23, 28, 33, 38, 43 }; }
        return { 28, 33, 38, 43 };
    case Instrument::Violin: return { 55, 62, 69, 76 };
    case Instrument::Cello: return { 36, 43, 50, 57 };
    }
    return {};
}

double InstrumentLab::fretDistance(double scaleLength, int fret)
{
    return scaleLength * (1.0 - std::pow(2.0, -std::max(0, fret) / 12.0));
}

TrumpetFingering InstrumentLab::trumpet(int soundingPitch, int writtenOffset)
{
    // Standard B-flat trumpet chart, written F#3 through C6.
    // https://www.trumpetfingering.com/chart/
    static constexpr int masks[] = {
        7, 5, 6, 3, 1, 2,                         // F#3 to B3
        0, 7, 5, 6, 3, 1, 2, 0, 6, 3, 1, 2,    // C4 to B4
        0, 3, 1, 2, 0, 1, 2, 0, 6, 3, 1, 2,    // C5 to B5
        0                                       // C6
    };
    const int written = soundingPitch + writtenOffset;
    if (written < 54 || written > 84) { return {}; }
    const int mask = masks[written - 54];
    const int lowering = ((mask & 1) ? 2 : 0) + ((mask & 2) ? 1 : 0) + ((mask & 4) ? 3 : 0);
    const int openPitch = written + lowering;
    int partial = 0;
    switch (openPitch) {
    case 60: partial = 2; break;
    case 67: partial = 3; break;
    case 72: partial = 4; break;
    case 76: partial = 5; break;
    case 79: partial = 6; break;
    case 84: partial = 8; break;
    default: break;
    }
    return { mask, partial };
}

int InstrumentLab::fluteKeys(int pitch)
{
    // Closed-G# Boehm flute, C foot. Standard first two octaves.
    // https://pipersongbook.com/flute-fingering-chart
    constexpr int T=1, L1=2, L2=4, L3=8, G=16, R1=32, R2=64, R3=128, E=256, CS=512, C=1024;
    constexpr int left = T|L1|L2|L3, all = left|R1|R2|R3;
    static constexpr int keys[] = {
        all|C, all|CS, all, all|E, left|R1|R2|E, left|R1|E, left|R3|E,
        left|E, left|G|E, T|L1|L2|E, T|L1|R1|E, T|L1|E,
        L1|E, E, T|L2|L3|R1|R2|R3, T|L2|L3|R1|R2|R3|E,
        left|R1|R2|E, left|R1|E, left|R3|E, left|E, left|G|E,
        T|L1|L2|E, T|L1|R1|E, T|L1|E, L1|E
    };
    return pitch >= 60 && pitch <= 84 ? keys[pitch - 60] : -1;
}

std::vector<Position> InstrumentLab::resolve(Instrument instrument, const std::vector<int>& pitches,
                                              int maxSemitones, int previousPosition, int bassStrings)
{
    const auto strings = tuning(instrument, bassStrings);
    std::vector<Position> best;
    for (int pitch : pitches) { best.push_back({ pitch, -1, 0 }); }
    if (maxSemitones < 0) { return best; }
    // States with the same occupied strings and fret span have identical future
    // choices. Keep only the cheapest path to each state, including skipped notes.
    using Key = std::tuple<unsigned, int, int>;
    struct State { double cost = 0; std::array<size_t, 6> pitchIndices {}; };
    std::map<Key, State> states;
    states[{ 0, 1000, 0 }] = {};
    for (size_t i = 0; i < pitches.size(); ++i) {
        auto next = states; // Skipping this pitch leaves the state unchanged.
        for (const auto& entry : states) {
            const auto [used, low, high] = entry.first;
            for (size_t s = 0; s < strings.size(); ++s) {
                const int fret = pitches[i] - strings[s];
                if ((used & (1u << s)) || fret < 0 || fret > maxSemitones) { continue; }
                const int nextLow = fret ? std::min(low, fret) : low;
                const int nextHigh = fret ? std::max(high, fret) : high;
                const bool fretted = instrument == Instrument::Guitar || instrument == Instrument::Bass;
                if (nextHigh && nextHigh - nextLow > (fretted && nextLow >= 12 ? 6 : 4)) { continue; }
                const double cost = entry.second.cost + (fret ? 1.0 : 0.0)
                    + (fret ? std::abs(fret - previousPosition) * 0.2 : 0)
                    + (nextHigh ? (nextHigh - nextLow) * 0.1 : 0);
                const Key key { used | (1u << s), nextLow, nextHigh };
                auto found = next.find(key);
                if (found == next.end() || cost < found->second.cost) {
                    State state = entry.second;
                    state.cost = cost;
                    state.pitchIndices[s] = i;
                    next[key] = std::move(state);
                }
            }
        }
        states.swap(next);
    }
    size_t bestCount = 0;
    double bestCost = std::numeric_limits<double>::infinity();
    for (const auto& entry : states) {
        const unsigned occupied = std::get<0>(entry.first);
        unsigned used = occupied;
        if ((instrument == Instrument::Violin || instrument == Instrument::Cello) && used) {
            while (!(used & 1u)) { used >>= 1; }
            if (used & (used + 1u)) { continue; }
        }
        const auto& state = entry.second;
        size_t count = 0;
        for (unsigned mask = occupied; mask; mask &= mask - 1) { ++count; }
        if (count > bestCount || (count == bestCount && state.cost < bestCost)) {
            bestCount = count;
            bestCost = state.cost;
            for (auto& p : best) { p.stringIndex = -1; p.semitones = 0; }
            for (size_t s = 0; s < strings.size(); ++s) {
                if (!(occupied & (1u << s))) { continue; }
                const size_t i = state.pitchIndices[s];
                best[i] = { pitches[i], int(s), pitches[i] - strings[s] };
            }
        }
    }
    return best;
}
