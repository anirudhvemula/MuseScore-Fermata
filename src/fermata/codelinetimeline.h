// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <map>
#include <vector>

namespace mu::fermata {
// Lines are added in onset order within each track.
class CodeLineTimeline
{
public:
    void clear() { m_tracks.clear(); }
    void add(int track, double start, double end, int index)
    {
        auto& lines = m_tracks[track];
        const double latestEnd = lines.empty() ? end : std::max(end, lines.back().latestEnd);
        lines.push_back({ start, end, latestEnd, index });
    }
    std::vector<int> active(double position) const
    {
        std::vector<const Line*> matches;
        for (const auto& entry : m_tracks) {
            const auto& lines = entry.second;
            auto end = std::upper_bound(lines.begin(), lines.end(), position,
                [](double t, const Line& line) { return t < line.start; });
            while (end != lines.begin()) {
                --end;
                if (end->latestEnd <= position) { break; }
                if (end->end > position) { matches.push_back(&*end); }
            }
        }
        std::sort(matches.begin(), matches.end(), [](const Line* a, const Line* b) {
            return a->start == b->start ? a->index < b->index : a->start > b->start;
        });
        std::vector<int> result;
        for (const auto* line : matches) { result.push_back(line->index); }
        return result;
    }

private:
    struct Line { double start, end, latestEnd; int index; };
    std::map<int, std::vector<Line>> m_tracks;
};
}
