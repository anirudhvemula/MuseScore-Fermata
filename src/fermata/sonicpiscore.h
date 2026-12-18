// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "sonicpigenerator.h"
#include "sonicpitrackfilter.h"
#include "notation/inotation.h"
#include "notation/imasternotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationplayback.h"
#include "engraving/dom/score.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include <cmath>
#include <algorithm>

namespace mu::fermata {
// Use the same order for the track selector, line highlighting and export.
inline std::vector<engraving::InstrumentTrackId> performedTracks(const notation::INotationPtr& notation,
                                                               const notation::INotationPlayback& playback)
{
    const auto score = notation->elements() ? notation->elements()->msScore() : nullptr;
    const bool master = notation->isMaster();
    return selectSonicPiTracks(playback.existingTrackIdSet(), [&](const auto& id) {
        return !(id == playback.metronomeTrackId()) && !playback.isChordSymbolsTrack(id)
               && (master || (score && score->partById(id.partId)));
    });
}

inline double soundingMidiPitch(const muse::mpe::NoteEvent& note)
{
    return muse::mpe::ZERO_PITCH_LEVEL_MIDI_EQUIVALENT
           + double(note.pitchCtx().nominalPitchLevel) / muse::mpe::PITCH_LEVEL_STEP;
}

inline const engraving::Instrument* trackInstrument(const engraving::Part* part, const engraving::InstrumentTrackId& id)
{
    if (!part) { return nullptr; }
    const auto instrument = part->instrumentById(id.instrumentId);
    return instrument ? instrument : part->instrument();
}

// The performance stream always uses the master's staff and voice numbers.
// Excerpts can omit staves and can compact the remaining voices.
inline int localStaff(engraving::Score* score, const muse::mpe::NoteEvent& note)
{
    const auto& a = note.arrangementCtx();
    auto excerpt = score ? score->excerpt() : nullptr;
    if (!excerpt) { return int(a.staffLayerIndex); }
    const auto& mapping = excerpt->tracksMapping();
    const auto source = a.staffLayerIndex * engraving::MAX_VOICES + a.voiceLayerIndex;
    const auto it = mapping.find(source);
    return it == mapping.end() ? -1 : int(it->second / engraving::MAX_VOICES);
}

template<typename PlaybackData, typename Visitor>
void visitPerformedNotes(engraving::Score* score, const PlaybackData& data, int track, bool percussion, Visitor visit)
{
    std::string synth = "piano";
    switch (data.setupData.soundId()) {
    case muse::mpe::SoundId::Violin: synth = "blade"; break;
    case muse::mpe::SoundId::Violoncello: synth = "dark_ambience"; break;
    case muse::mpe::SoundId::Flute: synth = "sine"; break;
    case muse::mpe::SoundId::BassGuitar: synth = "fm"; break;
    default: break;
    }
    for (const auto& entry : data.originEvents) {
        for (const auto& event : entry.second) {
            const auto* note = std::get_if<muse::mpe::NoteEvent>(&event);
            if (!note || !note->arrangementCtx().hasStart() || !note->arrangementCtx().hasEnd()) { continue; }
            const auto& a = note->arrangementCtx();
            const int staff = localStaff(score, *note);
            if (staff < 0) { continue; }
            const double pitch = soundingMidiPitch(*note);
            const double amplitude = std::clamp(double(note->expressionCtx().nominalDynamicLevel)
                                     / muse::mpe::MAX_DYNAMIC_LEVEL, 0.0, 1.0) * 0.7;
            visit(SonicPiNote { track, pitch, a.actualTimestamp, a.actualDuration, amplitude, synth, percussion }, staff);
        }
    }
}

inline std::vector<SonicPiNote> sonicPiNotes(const notation::INotationPtr& notation)
{
    std::vector<SonicPiNote> notes;
    auto master = notation ? notation->masterNotation() : nullptr;
    auto playback = master ? master->playback() : nullptr;
    if (!playback) { return notes; }
    auto score = notation->elements() ? notation->elements()->msScore() : nullptr;
    int track = 0;
    for (const auto& id : performedTracks(notation, *playback)) {
        const auto& data = playback->trackPlaybackData(id);
        if (!data.isValid()) { continue; }
        const auto instrument = trackInstrument(score ? score->partById(id.partId) : nullptr, id);
        const bool percussion = instrument && instrument->useDrumset();
        visitPerformedNotes(score, data, track, percussion, [&](SonicPiNote n, int) {
            notes.push_back(std::move(n));
        });
        ++track;
    }
    return notes;
}
}
