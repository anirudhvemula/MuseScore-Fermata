// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <vector>

namespace mu::fermata {
// Keep master track ordering stable while excluding tracks outside an excerpt.
template<typename Tracks, typename IsIncluded>
auto selectSonicPiTracks(const Tracks& tracks, IsIncluded isIncluded)
{
    std::vector<typename Tracks::value_type> selected;
    for (const auto& track : tracks) {
        if (isIncluded(track)) { selected.push_back(track); }
    }
    std::sort(selected.begin(), selected.end());
    return selected;
}
}
