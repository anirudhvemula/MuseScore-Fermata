// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "fourierstudio.h"

namespace mu::fermata {
struct SonicPiNote {
    int track = 0;
    double pitch = 60;
    int64_t startUs = 0;
    int64_t durationUs = 0;
    double amplitude = 0.7;
    std::string synth = "piano";
    bool percussion = false;
};
struct SonicPiScript {
    struct EventLine {
        size_t source;
        int line;
    };

    std::string code;
    // In playback order within each track. Loops and chords can reuse lines.
    std::vector<EventLine> eventLines;
};
class SonicPiGenerator
{
public:
    enum class LineMap { Include, Omit };
    static SonicPiScript generate(const std::vector<SonicPiNote>& notes, const std::string& title,
                                  LineMap lineMap = LineMap::Include);
    static std::string safeSynth(const std::string& name);
    static std::string percussionSample(int midiPitch);
    static std::string harmonicScript(const std::vector<Harmonic>& harmonics, double frequency, double gain, double sampleRate);
};
}
