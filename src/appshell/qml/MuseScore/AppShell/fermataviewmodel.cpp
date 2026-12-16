// SPDX-License-Identifier: GPL-3.0-only
#include "fermataviewmodel.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>

#include "appshell/fermataviewsettings.h"
#include "audio/common/visualizationbuffer.h"
#include "engraving/dom/score.h"
#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationplayback.h"
#include "notation/view/inotationviewstate.h"

using namespace mu::appshell;
using namespace mu::notation;
using namespace muse;

static const QStringList BOOL_SETTINGS {
    "instrument", "waveform", "spectrum", "labels", "logFrequency", "linearAmplitude",
    "fundamental", "harmonics", "peakHold", "triggered"
};
static const QStringList INT_SETTINGS { "waveMs", "fftSize", "frequencyRange", "channel" };
static const QStringList REAL_SETTINGS { "lookAhead", "gain", "horizontal", "leftVertical", "rightVertical" };

FermataViewModel::FermataViewModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

void FermataViewModel::init()
{
    if (m_initialized) {
        return;
    }
    m_initialized = true;
    for (const auto& group : { BOOL_SETTINGS, INT_SETTINGS, REAL_SETTINGS }) {
        for (const QString& name : group) {
            settings()->valueChanged(fermata::key(name.toStdString())).onReceive(this, [this](const Val&) {
                settingsUpdated();
            });
        }
    }
    settings()->valueChanged(fermata::key("enabled")).onReceive(this, [this](const Val&) {
        applyViewMode();
        updateCapture();
        ++m_revision;
        emit settingsChanged();
    });
    projectSession()->currentNotationChanged().onNotify(this, [this]() { notationChanged(); });
    playbackController()->isPlayingChanged().onReceive(this, [this](bool playing) {
        m_playing = playing;
        if (!playing && playbackController()->playbackPosition().raw() <= 0.0) {
            m_analysis = {};
        }
        updateCapture();
    });
    playbackController()->playbackPositionChanged().onReceive(this, [this](audio::secs_t pos) {
        if (pos.raw() < m_position - 0.1 || pos.raw() > m_position + 0.6) {
            resetCapture();
        }
        m_position = pos.raw();
        if (!m_playing && m_position <= 0.0) {
            m_analysis = {};
        }
        updateFrame();
    });
    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        m_position = playbackController()->playbackPosition().raw();
        {
            std::lock_guard<std::mutex> lock(m_snapshotMutex);
            if (m_pendingReady) {
                m_analysis = std::move(m_pending);
                m_pendingReady = false;
            }
        }
        updateFrame();
    });
    m_playing = playbackController()->isPlaying();
    notationChanged();
    updateCapture();
}

FermataViewModel::~FermataViewModel()
{
    stopWorker();
    if (m_modeApplied && m_notation) {
        m_notation->viewState()->setViewMode(m_previousMode);
        m_notation->setViewMode(m_previousMode);
    }
}

bool FermataViewModel::enabled() const
{
    return fermata::enabled();
}

double FermataViewModel::horizontal() const
{
    return settings()->value(fermata::key("horizontal")).toDouble();
}

double FermataViewModel::leftVertical() const
{
    return settings()->value(fermata::key("leftVertical")).toDouble();
}

double FermataViewModel::rightVertical() const
{
    return settings()->value(fermata::key("rightVertical")).toDouble();
}

QVariant FermataViewModel::setting(const QString& name) const
{
    const Val value = settings()->value(fermata::key(name.toStdString()));
    if (BOOL_SETTINGS.contains(name)) {
        return value.toBool();
    }
    if (INT_SETTINGS.contains(name)) {
        return value.toInt();
    }
    if (REAL_SETTINGS.contains(name)) {
        return value.toDouble();
    }
    return {};
}

void FermataViewModel::setSetting(const QString& name, const QVariant& value)
{
    Val result;
    if (BOOL_SETTINGS.contains(name)) {
        result = Val(value.toBool());
    } else if (INT_SETTINGS.contains(name)) {
        const int v = value.toInt();
        if ((name == "waveMs" && !QList<int> { 10, 20, 30, 50, 100, 250 }.contains(v))
            || (name == "fftSize" && !QList<int> { 2048, 4096, 8192, 16384 }.contains(v))
            || (name == "frequencyRange" && !QList<int> { 500, 1000, 2500, 5000, 10000, 0 }.contains(v))
            || (name == "channel" && (v < 0 || v > 2))) {
            return;
        }
        result = Val(v);
    } else if (REAL_SETTINGS.contains(name)) {
        const double v = value.toDouble();
        if (!std::isfinite(v)) {
            return;
        }
        result = Val(name == "lookAhead" ? std::clamp(v, 1.0, 10.0)
                     : name == "gain" ? std::clamp(v, 0.25, 8.0) : std::clamp(v, 0.15, 0.85));
    } else {
        return;
    }
    settings()->setSharedValue(fermata::key(name.toStdString()), result);
}

void FermataViewModel::settingsUpdated()
{
    m_fftSize.store(setting("fftSize").toInt());
    m_waveMs.store(setting("waveMs").toInt());
    m_channel.store(setting("channel").toInt());
    m_triggered.store(setting("triggered").toBool());
    ++m_revision;
    emit settingsChanged();
    updateCapture();
}

void FermataViewModel::saveLayout(double horizontal, double left, double right)
{
    setSetting("horizontal", horizontal);
    setSetting("leftVertical", left);
    setSetting("rightVertical", right);
}

void FermataViewModel::resetLayout()
{
    saveLayout(0.7, 0.55, 0.5);
}

double FermataViewModel::lookAhead() const
{
    return setting("lookAhead").toDouble();
}

void FermataViewModel::applyViewMode()
{
    if (!m_notation) {
        return;
    }
    if (enabled() && !m_modeApplied) {
        m_previousMode = m_notation->viewMode();
        m_notation->viewState()->setViewMode(ViewMode::LINE);
        m_notation->setViewMode(ViewMode::LINE);
        m_modeApplied = true;
    } else if (!enabled() && m_modeApplied) {
        m_notation->viewState()->setViewMode(m_previousMode);
        m_notation->setViewMode(m_previousMode);
        m_modeApplied = false;
    }
}

void FermataViewModel::notationChanged()
{
    if (m_notation) {
        if (auto master = m_notation->masterNotation()) {
            if (auto playback = master->playback()) {
                playback->tracksDataChanged().disconnect(this);
            }
        }
        if (m_modeApplied) {
            m_notation->viewState()->setViewMode(m_previousMode);
            m_notation->setViewMode(m_previousMode);
        }
    }
    m_modeApplied = false;
    m_notation = projectSession()->currentNotation();
    m_selectedTrack = 0;
    m_position = playbackController()->playbackPosition().raw();
    resetCapture();
    applyViewMode();
    if (m_notation && m_notation->masterNotation() && m_notation->masterNotation()->playback()) {
        m_notation->masterNotation()->playback()->tracksDataChanged().onReceive(this,
            [this](const engraving::InstrumentTrackIdSet&) { rebuildNotes(); });
    }
    rebuildNotes();
    updateCapture();
}

void FermataViewModel::rebuildNotes()
{
    m_notes.clear();
    m_tracks = { tr("All instruments") };
    m_filters = { { 0, -1 } };
    m_maxDuration = 0.0;
    auto playback = m_notation && m_notation->masterNotation() ? m_notation->masterNotation()->playback() : nullptr;
    if (playback) {
        const auto ids = playback->existingTrackIdSet();
        std::vector<engraving::InstrumentTrackId> ordered(ids.begin(), ids.end());
        std::sort(ordered.begin(), ordered.end());
        int track = 0;
        for (const auto& id : ordered) {
            if (id == playback->metronomeTrackId() || playback->isChordSymbolsTrack(id)) {
                continue;
            }
            const auto& data = playback->trackPlaybackData(id);
            if (!data.isValid() || data.setupData.category == mpe::SoundCategory::Percussions) {
                continue;
            }
            const auto name = playback->trackName(id);
            const QString title = name ? QString::fromStdString(*name) : tr("Instrument %1").arg(track + 1);
            ++track;
            m_tracks.append(title);
            m_filters.push_back({ track, -1 });
            std::set<int> staves;
            for (const auto& entry : data.originEvents) {
                for (const auto& event : entry.second) {
                    const auto* note = std::get_if<mpe::NoteEvent>(&event);
                    if (!note || !note->arrangementCtx().hasStart() || !note->arrangementCtx().hasEnd()) {
                        continue;
                    }
                    const auto& a = note->arrangementCtx();
                    const int pitch = static_cast<int>(std::lround(
                        mpe::ZERO_PITCH_LEVEL_MIDI_EQUIVALENT
                        + double(note->pitchCtx().nominalPitchLevel) / mpe::PITCH_LEVEL_STEP));
                    if (pitch < 21 || pitch > 108) {
                        continue;
                    }
                    const double start = a.actualTimestamp / 1000000.0;
                    const double duration = a.actualDuration / 1000000.0;
                    staves.insert(a.staffLayerIndex);
                    const int color = data.setupData.category == mpe::SoundCategory::Keyboards && track == 1
                                      ? (a.staffLayerIndex % 2) : 2 + ((track - 1) % 4);
                    m_notes.push_back({ start, start + duration, pitch, color, track, int(a.staffLayerIndex) });
                    m_maxDuration = std::max(m_maxDuration, duration);
                }
            }
            if (staves.size() > 1) {
                for (int staff : staves) {
                    m_tracks.append(tr("%1 · Staff %2").arg(title).arg(staff + 1));
                    m_filters.push_back({ track, staff });
                }
            }
        }
    }
    std::sort(m_notes.begin(), m_notes.end(), [](const VisualNote& a, const VisualNote& b) { return a.start < b.start; });
    if (m_selectedTrack >= m_tracks.size()) {
        m_selectedTrack = 0;
    }
    emit tracksChanged();
    updateFrame();
}

void FermataViewModel::setSelectedTrack(int index)
{
    if (index >= 0 && index < m_tracks.size() && index != m_selectedTrack) {
        m_selectedTrack = index;
        emit tracksChanged();
        updateFrame();
    }
}

void FermataViewModel::updateFrame()
{
    m_visible.clear();
    if (enabled() && setting("instrument").toBool()) {
        const double from = m_position - m_maxDuration;
        auto it = std::lower_bound(m_notes.begin(), m_notes.end(), from,
            [](const VisualNote& n, double t) { return n.start < t; });
        for (; it != m_notes.end() && it->start <= m_position + lookAhead(); ++it) {
            const auto filter = m_filters[m_selectedTrack];
            if (it->end > m_position && (!filter.track || (it->track == filter.track
                && (filter.staff < 0 || it->staff == filter.staff)))) {
                m_visible.push_back(*it);
            }
        }
    }
    emit frameChanged();
}

void FermataViewModel::audition(int pitch)
{
    if (!m_notation || pitch < 21 || pitch > 108) {
        return;
    }
    auto elements = m_notation->elements();
    auto score = elements ? elements->msScore() : nullptr;
    auto segment = score ? score->firstSegment(engraving::SegmentType::ChordRest) : nullptr;
    if (segment) {
        playback::IPlaybackController::PlayParams params;
        params.duration = 250000;
        playbackController()->playNotes({ engraving::NoteVal(pitch) }, 0, segment, params);
    }
}

bool FermataViewModel::wantsCapture() const
{
    return enabled() && m_playing && (setting("waveform").toBool() || setting("spectrum").toBool());
}

void FermataViewModel::updateCapture()
{
    const bool capture = wantsCapture();
    if (capture && !m_running.load()) {
        m_fftSize.store(setting("fftSize").toInt());
        m_waveMs.store(setting("waveMs").toInt());
        m_channel.store(setting("channel").toInt());
        m_triggered.store(setting("triggered").toBool());
        m_running.store(true);
        audio::visualizationBuffer().setEnabled(true);
        m_worker = std::thread([this]() { analysisLoop(); });
    } else if (!capture) {
        stopWorker();
    }
    if (enabled() && m_playing) {
        m_timer.start();
    } else {
        m_timer.stop();
    }
    updateFrame();
}

void FermataViewModel::stopWorker()
{
    if (m_running.exchange(false)) {
        audio::visualizationBuffer().setEnabled(false);
        if (m_worker.joinable()) {
            m_worker.join();
        }
    }
    std::lock_guard<std::mutex> lock(m_snapshotMutex);
    m_pendingReady = false;
}

void FermataViewModel::resetCapture()
{
    stopWorker();
    m_analysis = {};
    if (wantsCapture()) {
        updateCapture();
    }
}

void FermataViewModel::analysisLoop()
{
    auto& buffer = audio::visualizationBuffer();
    audio::VisualizationBuffer::Packet packet;
    constexpr size_t CAPACITY = 131072;
    std::vector<float> left(CAPACITY), right(CAPACITY), mono;
    size_t written = 0;
    uint32_t generation = buffer.generation();
    double rate = 0.0;
    double lastPitch = 0.0;
    int stablePitch = 0;
    int size = 8192;
    mu::fermata::AudioAnalysis analyzer(size);
    std::vector<float> smoothed, peaks;
    auto nextAnalysis = std::chrono::steady_clock::now();

    while (m_running.load(std::memory_order_acquire)) {
        bool received = false;
        while (buffer.pop(packet)) {
            if (packet.generation != buffer.generation()) {
                continue;
            }
            if (generation != packet.generation || rate != packet.sampleRate) {
                generation = packet.generation;
                rate = packet.sampleRate;
                written = 0;
                smoothed.clear();
                peaks.clear();
                lastPitch = 0.0;
                stablePitch = 0;
            }
            for (size_t i = 0; i < packet.frames; ++i) {
                left[written % CAPACITY] = packet.left[i];
                right[written % CAPACITY] = packet.right[i];
                ++written;
            }
            received = true;
        }
        const auto now = std::chrono::steady_clock::now();
        const int requestedSize = m_fftSize.load();
        if (requestedSize != size) {
            size = requestedSize;
            analyzer.setSize(size);
            smoothed.clear();
            peaks.clear();
        }
        if (received && rate >= 8000 && written >= static_cast<size_t>(size) && now >= nextAnalysis) {
            const size_t waveCount = std::min(CAPACITY, static_cast<size_t>(rate * m_waveMs.load() / 1000.0));
            const size_t count = std::max(static_cast<size_t>(size), std::min(written, waveCount + size_t(2048)));
            mono.resize(count);
            const int channel = m_channel.load();
            double monoEnergy = 0.0, leftEnergy = 0.0, rightEnergy = 0.0;
            for (size_t i = 0; i < count; ++i) {
                const size_t index = (written - count + i) % CAPACITY;
                const float l = left[index], r = right[index];
                mono[i] = channel == 1 ? l : channel == 2 ? r : (l + r) * 0.5f;
                monoEnergy += mono[i] * mono[i];
                leftEnergy += l * l;
                rightEnergy += r * r;
            }
            // Preserve an anti-phase stereo signal when the mono sum nearly cancels.
            if (channel == 0 && monoEnergy < std::max(leftEnergy, rightEnergy) * 0.02) {
                const auto& source = leftEnergy >= rightEnergy ? left : right;
                for (size_t i = 0; i < count; ++i) {
                    mono[i] = source[(written - count + i) % CAPACITY];
                }
            }
            auto result = analyzer.analyze(mono, rate);
            VisualAnalysis snapshot;
            snapshot.sampleRate = rate;
            snapshot.fftSize = size;
            if (smoothed.size() != result.spectrumDb.size()) {
                smoothed = result.spectrumDb;
                peaks = smoothed;
            } else {
                for (size_t i = 0; i < smoothed.size(); ++i) {
                    smoothed[i] = 0.65f * smoothed[i] + 0.35f * result.spectrumDb[i];
                    peaks[i] = std::max(smoothed[i], peaks[i] - 1.0f);
                }
            }
            snapshot.spectrum = smoothed;
            snapshot.peaks = peaks;
            if (result.fundamental > 0 && result.confidence >= 0.92) {
                if (lastPitch > 0 && std::abs(result.fundamental / lastPitch - 1.0) < 0.02) {
                    ++stablePitch;
                } else {
                    stablePitch = 1;
                }
                lastPitch = result.fundamental;
                if (stablePitch >= 3) {
                    snapshot.fundamental = lastPitch;
                }
            } else {
                lastPitch = 0.0;
                stablePitch = 0;
            }
            const size_t length = std::min(waveCount, count);
            size_t end = count;
            if (m_triggered.load() && count > length + 2) {
                const size_t search = std::min<size_t>(count - length - 1, 2048);
                for (size_t d = 1; d <= search; ++d) {
                    const size_t start = count - length - d;
                    if (mono[start - 1] <= 0.0f && mono[start] > 0.0f) {
                        end = count - d;
                        break;
                    }
                }
            }
            snapshot.wave.assign(mono.begin() + (end - length), mono.begin() + end);
            {
                std::lock_guard<std::mutex> lock(m_snapshotMutex);
                m_pending = std::move(snapshot);
                m_pendingReady = true;
            }
            nextAnalysis = now + std::chrono::milliseconds(40);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}
