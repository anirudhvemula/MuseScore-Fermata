// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <vector>

namespace mu::fermata {
enum class Instrument { Guitar, Bass, Violin, Cello };
struct Position {
    int pitch = 0;
    int stringIndex = -1; // low to high
    int semitones = 0;
};
struct TrumpetFingering {
    int valves = -1; // bit 0 is valve 1
    int partial = 0;
};

class InstrumentLab
{
public:
    static std::vector<int> tuning(Instrument instrument, int bassStrings = 4);
    static double fretDistance(double scaleLength, int fret);
    static TrumpetFingering trumpet(int soundingPitch, int writtenOffset = 2);
    // Bits: thumb, L1..L3, G#, R1..R3, Eb, low C#, low C.
    static int fluteKeys(int writtenPitch);
    // Resolve a simultaneous group. An unplayable pitch has stringIndex -1.
    static std::vector<Position> resolve(Instrument instrument, const std::vector<int>& pitches,
                                         int maxSemitones, int previousPosition = 0, int bassStrings = 4);
};
}
