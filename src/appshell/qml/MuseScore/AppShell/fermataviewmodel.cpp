// SPDX-License-Identifier: GPL-3.0-only
#include "fermataviewmodel.h"
#include "fermata/fourierstudio.h"
#include "fermata/instrumentlab.h"
#include "fermata/sonicpiscore.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>
#include <QDir>
#include <QSaveFile>

#include "appshell/fermataviewsettings.h"
#include "fermata/audiocapture.h"
#include "engraving/dom/score.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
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
static const QStringList REAL_SETTINGS { "lookAhead", "gain", "horizontal", "leftVertical", "rightVertical", "scoreSplitRatio" };

static double boundedRealSetting(const QString& name, double value)
{
    if (name == "lookAhead") { return std::clamp(value, 1.0, 10.0); }
    if (name == "gain") { return std::clamp(value, 0.25, 8.0); }
    return std::clamp(value, 0.15, 0.85);
}

static bool validIntegerSetting(const QString& name, int value)
{
    if (name == "waveMs") {
        return value == 10 || value == 20 || value == 30 || value == 50 || value == 100 || value == 250;
    }
    if (name == "fftSize") {
        return value == 2048 || value == 4096 || value == 8192 || value == 16384;
    }
    if (name == "frequencyRange") {
        return value == 0 || value == 500 || value == 1000 || value == 2500 || value == 5000 || value == 10000;
    }
    return name == "channel" && value >= 0 && value <= 2;
}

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
    m_scriptPool.setMaxThreadCount(1);
    m_editTimer.setSingleShot(true);
    m_editTimer.setInterval(70);
    connect(&m_editTimer, &QTimer::timeout, this, &FermataViewModel::rebuildNotes);
    for (const auto& group : { BOOL_SETTINGS, INT_SETTINGS, REAL_SETTINGS }) {
        for (const QString& name : group) {
            settings()->valueChanged(fermata::key(name.toStdString())).onReceive(this, [this](const Val&) {
                settingsUpdated();
            });
        }
    }
    settings()->valueChanged(fermata::key("enabled")).onReceive(this, [this](const Val&) {
        applyViewMode();
        rebuildNotes();
        updateCapture();
        ++m_revision;
        emit settingsChanged();
    });
    projectSession()->currentNotationChanged().onNotify(this, [this]() { notationChanged(); });
    playbackController()->isPlayingChanged().onReceive(this, [this](bool playing) {
        m_playing = playing;
        if (!playing && playbackController()->playbackPosition().raw() <= 0.0) {
            m_analysis = {};
            m_fourierAnalysis = {};
            emit liveFourierFrameCleared();
        }

        updateCapture();
    });
    playbackController()->playbackSeeked().onReceive(this, [this](audio::secs_t) {
        resetCapture();
        updateCapture();
    });
    playbackController()->playbackPositionChanged().onReceive(this, [this](audio::secs_t pos) {
        if (m_timer.isActive() && pos.raw() + 0.001 < m_position) {
            resetCapture(); // A loop wrap can arrive without a seek notification.
            m_position = pos.raw();
        }
        if (m_timer.isActive() || !enabled()) {
            return; // The playback timer already reads the latest position.
        }
        m_position = pos.raw();
        if (!m_playing && m_position <= 0.0) {
            m_analysis = {};
            m_fourierAnalysis = {};
            emit liveFourierFrameCleared();
        }
        updateFrame();
    });
    m_captureTimer.setSingleShot(true);
    m_captureTimer.setInterval(5000);
    connect(&m_captureTimer, &QTimer::timeout, this, [this]() {
        m_captureRequested.store(false);
        emit fourierCaptureFailed();
    });
    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        m_position = playbackController()->playbackPosition().raw();
        bool liveFrame = false;
        bool requestedCapture = false;
        {
            std::lock_guard<std::mutex> lock(m_snapshotMutex);
            if (m_pendingReady) {
                m_analysis = std::move(m_pending);
                m_pendingReady = false;
                liveFrame = !m_analysis.coefficients.empty();
                requestedCapture = m_analysis.requestedCapture;
            }
        }
        if (liveFrame) {
            m_fourierAnalysis = m_analysis;
            emit liveFourierFrameUpdated();
        }
        if (requestedCapture && m_captureTimer.isActive()) {
            m_captureTimer.stop();
            emit fourierFrameCaptured();
        }
        updateFrame();
    });
    m_playing = playbackController()->isPlaying();
    notationChanged();
}

FermataViewModel::~FermataViewModel()
{
    stopWorker();
    m_scriptPool.clear();
    m_scriptPool.waitForDone();
}

bool FermataViewModel::enabled() const
{
    return fermata::enabled();
}

double FermataViewModel::horizontal() const
{
    return setting("horizontal").toDouble();
}

double FermataViewModel::leftVertical() const
{
    return setting("leftVertical").toDouble();
}

double FermataViewModel::rightVertical() const
{
    return setting("rightVertical").toDouble();
}

QVariant FermataViewModel::setting(const QString& name) const
{
    const auto key = fermata::key(name.toStdString());
    const Val value = settings()->value(key);
    if (BOOL_SETTINGS.contains(name)) {
        return value.toBool();
    }
    if (INT_SETTINGS.contains(name)) {
        const int v = value.toInt();
        return validIntegerSetting(name, v) ? v : settings()->defaultValue(key).toInt();
    }
    if (REAL_SETTINGS.contains(name)) {
        const double v = value.toDouble();
        return std::isfinite(v) ? boundedRealSetting(name, v) : settings()->defaultValue(key).toDouble();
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
        if (!validIntegerSetting(name, v)) {
            return;
        }
        result = Val(v);
    } else if (REAL_SETTINGS.contains(name)) {
        const double v = value.toDouble();
        if (!std::isfinite(v)) {
            return;
        }
        result = Val(boundedRealSetting(name, v));
    } else {
        return;
    }
    settings()->setSharedValue(fermata::key(name.toStdString()), result);
}

void FermataViewModel::readCaptureSettings()
{
    m_fftSize.store(setting("fftSize").toInt());
    m_waveMs.store(setting("waveMs").toInt());
    m_channel.store(setting("channel").toInt());
    m_triggered.store(setting("triggered").toBool());
}

void FermataViewModel::settingsUpdated()
{
    readCaptureSettings();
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
    setSetting("scoreSplitRatio", 0.5);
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
    // Only the painting layout is temporary. The persisted score view
    // belongs to the user's explicit view-mode commands.
    const auto mode = enabled() ? ViewMode::LINE : m_notation->viewState()->viewMode();
    if (m_notation->viewMode() != mode) {
        m_notation->setViewMode(mode);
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
    }
    m_editTimer.stop();
    m_changedTracks.clear();
    m_notes.clear();
    ++m_scriptRevision;
    m_code.clear();
    m_codeTracks.clear();
    m_codeLinesByTrack.clear();
    emit codeChanged();
    m_notation = projectSession()->currentNotation();
    m_selectedTrack = 0;
    m_position = playbackController()->playbackPosition().raw();

    resetCapture();
    // NotationViewBase restores the saved mode while attaching the tab.
    // Apply our transient layout after every subscriber has attached.
    QTimer::singleShot(0, this, &FermataViewModel::applyViewMode);
    if (m_notation && m_notation->masterNotation() && m_notation->masterNotation()->playback()) {
        m_notation->masterNotation()->playback()->tracksDataChanged().onReceive(this,
            [this](const engraving::InstrumentTrackIdSet& ids) {
                if (!enabled()) { return; }
                m_changedTracks.insert(ids.begin(), ids.end());
                ++m_scriptRevision;
                m_editTimer.start();
            });
    }
    rebuildNotes();
    updateCapture();
}

void FermataViewModel::rebuildNotes()
{
    m_fingeringCache = {};
    const TrackFilter selected = size_t(m_selectedTrack) < m_filters.size() ? m_filters[m_selectedTrack] : TrackFilter {};
    auto previous = std::move(m_notes);
    m_notes.clear();
    m_tracks = { tr("All instruments") };
    m_filters = { TrackFilter {} };
    m_instrumentTypes = { 0 };
    m_maxDuration = 0.0;
    auto playback = enabled() && m_notation && m_notation->masterNotation() ? m_notation->masterNotation()->playback() : nullptr;
    if (playback) {
        auto score = m_notation->elements() ? m_notation->elements()->msScore() : nullptr;
        int track = 0;
        for (const auto& id : ::mu::fermata::performedTracks(m_notation, *playback)) {
            const auto& data = playback->trackPlaybackData(id);
            if (!data.isValid()) {
                continue;
            }
            const auto part = score ? score->partById(id.partId) : nullptr;
            const auto name = playback->trackName(id);
            const QString title = name ? QString::fromStdString(*name) : tr("Instrument %1").arg(track + 1);
            ++track;
            int instrumentType = 0;
            switch (data.setupData.soundId()) {
            case mpe::SoundId::Guitar: instrumentType = 1; break;
            case mpe::SoundId::BassGuitar: instrumentType = 2; break;
            case mpe::SoundId::Violin: instrumentType = 3; break;
            case mpe::SoundId::Violoncello: instrumentType = 4; break;
            case mpe::SoundId::Trumpet: instrumentType = 6; break;
            case mpe::SoundId::Flute: instrumentType = 7; break;
            default: break;
            }
            const auto instrument = ::mu::fermata::trackInstrument(part, id);
            const bool drums = instrument && instrument->useDrumset();
            if (drums) { instrumentType = 5; }
            const int offset = instrument ? -int(instrument->transpose().chromatic) : 0;
            const int firstStaff = !drums && part && !part->staves().empty() ? int(part->staves().front()->idx()) : -1;
            m_tracks.append(title);
            m_instrumentTypes.push_back(instrumentType);
            m_filters.push_back({ track, -1, firstStaff, id });
            if (m_filters[0].auditionStaff < 0) { m_filters[0].auditionStaff = firstStaff; }

            const auto old = previous.find(id);
            if (!m_changedTracks.empty() && !m_changedTracks.count(id) && old != previous.end() && old->second->index == track) {
                m_notes.emplace(id, old->second);
            } else {
                auto notes = std::make_shared<TrackNotes>();
                notes->index = track;
                ::mu::fermata::visitPerformedNotes(score, data, track - 1, drums, [&](::mu::fermata::SonicPiNote n, int staff) {
                    if (n.pitch < 0 || n.pitch > 127 || n.startUs < 0 || n.durationUs <= 0) { return; }
                    const double start = n.startUs / 1000000.0;
                    const double duration = n.durationUs / 1000000.0;
                    notes->staves.insert(staff);
                    const int color = data.setupData.category == mpe::SoundCategory::Keyboards && track == 1
                                      ? (staff % 2) : 2 + ((track - 1) % 4);
                    notes->visual.push_back({ start, start + duration, int(std::lround(n.pitch)), color, track, staff, drums, offset });
                    notes->maxDuration = std::max(notes->maxDuration, duration);
                    notes->script.push_back(std::move(n));
                });
                std::sort(notes->visual.begin(), notes->visual.end(), [](const VisualNote& a, const VisualNote& b) {
                    return a.start < b.start;
                });
                m_notes.emplace(id, std::move(notes));
            }
            const auto& notes = *m_notes.at(id);
            m_maxDuration = std::max(m_maxDuration, notes.maxDuration);
            if (notes.staves.size() > 1) {
                for (int staff : notes.staves) {
                    m_tracks.append(tr("%1 · Staff %2").arg(title).arg(staff + 1));
                    m_instrumentTypes.push_back(instrumentType);
                    m_filters.push_back({ track, staff, drums ? -1 : staff, id });
                }
            }
        }
    }
    m_changedTracks.clear();
    m_selectedTrack = 0;
    if (selected.track) {
        for (size_t i = 1; i < m_filters.size(); ++i) {
            if (m_filters[i].identity == selected.identity) {
                if (m_filters[i].staff == -1) { m_selectedTrack = int(i); }
                if (m_filters[i].staff == selected.staff) { m_selectedTrack = int(i); break; }
            }
        }
    }
    if (m_codeVisible && enabled()) {
        rebuildCode();
    }
    emit tracksChanged();
    updateFrame();
}

void FermataViewModel::setCodeVisible(bool visible)
{
    if (m_codeVisible == visible) {
        return;
    }
    m_codeVisible = visible;
    ++m_scriptRevision;
    m_scriptPool.clear();
    if (visible) {
        rebuildCode();
    } else {
        m_code.clear();
        m_codeTracks.clear();
        m_codeLinesByTrack.clear();
        emit codeChanged();
    }
    updateCodeLines(true);
    emit codeVisibleChanged();
}

void FermataViewModel::rebuildCode()
{
    // Only immutable snapshots cross threads. Queue at most one follow-up
    // and ignore obsolete completions after edits, tab changes or hiding code.
    const auto revision = ++m_scriptRevision;
    const auto title = m_notation ? m_notation->workTitle().toStdString() : "";
    m_scriptPool.clear();
    m_scriptPool.start([this, revision, title, tracks = m_notes]() {
        std::vector<::mu::fermata::SonicPiNote> exportNotes;
        for (const auto& entry : tracks) {
            const auto& events = entry.second->script;
            exportNotes.insert(exportNotes.end(), events.begin(), events.end());
        }
        const auto script = ::mu::fermata::SonicPiGenerator::generate(exportNotes, title);
        const auto code = QString::fromStdString(script.code);
        std::vector<int> lines(size_t(code.count('\n')), -1);
        ::mu::fermata::CodeLineTimeline timeline;
        for (const auto& event : script.eventLines) {
            const auto& n = exportNotes[event.source];
            lines[size_t(event.line)] = n.track;
            const double start = n.startUs / 1000000.0;
            const double end = start + std::max(n.durationUs / 1000000.0, n.percussion ? 0.12 : 0.0);
            timeline.add(n.track, start, end, event.line);
        }
        QMetaObject::invokeMethod(this, [this, revision, code, lines = std::move(lines), timeline = std::move(timeline)]() mutable {
            if (revision != m_scriptRevision || !m_codeVisible) { return; }
            m_codeTracks = std::move(lines);
            m_codeLinesByTrack = std::move(timeline);
            if (code != m_code) {
                m_code = code;
                emit codeChanged();
            }
            updateCodeLines(true);
        }, Qt::QueuedConnection);
    });
}

void FermataViewModel::setSelectedTrack(int index)
{
    if (index >= 0 && index < m_tracks.size() && index != m_selectedTrack) {
        m_selectedTrack = index;
        m_fingeringCache = {};
        emit tracksChanged();
        emit activeCodeChanged();
        updateFrame();
    }
}

void FermataViewModel::updateFrame()
{
    if (m_codeVisible) {
        updateCodeLines();
    }
    m_visible.clear();
    if (enabled() && setting("instrument").toBool() && size_t(m_selectedTrack) < m_filters.size()) {
        const double from = m_position - m_maxDuration;
        const double until = m_position + lookAhead();
        const auto& filter = m_filters[m_selectedTrack];
        for (const auto& entry : m_notes) {
            if (filter.track && entry.second->index != filter.track) { continue; }
            const auto& notes = entry.second->visual;
            auto it = std::lower_bound(notes.begin(), notes.end(), from,
                [](const VisualNote& n, double t) { return n.start < t; });
            for (; it != notes.end() && it->start <= until; ++it) {
                if (it->end > m_position && (filter.staff < 0 || it->staff == filter.staff)) {
                    m_visible.push_back(*it);
                }
            }
        }
    }
    emit frameChanged();
}

void FermataViewModel::audition(int pitch)
{
    if (!m_notation || pitch < 0 || pitch > 127) {
        return;
    }
    if (m_selectedTrack < 0 || size_t(m_selectedTrack) >= m_filters.size()) { return; }
    const int staff = m_filters[size_t(m_selectedTrack)].auditionStaff;
    if (staff < 0) { return; }
    auto elements = m_notation->elements();
    auto score = elements ? elements->msScore() : nullptr;
    auto playback = m_notation->masterNotation() ? m_notation->masterNotation()->playback() : nullptr;
    if (!score || !playback) { return; }
    const auto tick = engraving::Fraction::fromTicks(playback->secToTick(playbackController()->playbackPosition()));
    auto measure = score->tick2measureMM(tick);
    auto segment = measure ? measure->first(engraving::SegmentType::ChordRest) : nullptr;
    if (segment) {
        while (auto next = segment->next1(engraving::SegmentType::ChordRest)) {
            if (next->tick() > tick) { break; }
            segment = next;
        }
        playback::IPlaybackController::PlayParams params;
        params.duration = 250000;
        params.explicitAudition = true;
        playbackController()->playNotes({ engraving::NoteVal(pitch) }, staff, segment, params);
    }
}

int FermataViewModel::automaticInstrument() const
{
    return m_selectedTrack >= 0 && size_t(m_selectedTrack) < m_instrumentTypes.size()
        ? m_instrumentTypes[size_t(m_selectedTrack)] : 0;
}

QVariantList FermataViewModel::drumHits(bool includePitched) const
{
    QVariantList hits;
    if (m_selectedTrack < 0 || size_t(m_selectedTrack) >= m_filters.size()) { return hits; }
    const auto filter = m_filters[size_t(m_selectedTrack)];
    for (const auto& entry : m_notes) {
        if (filter.track && entry.second->index != filter.track) { continue; }
        const auto& notes = entry.second->visual;
        auto it = std::lower_bound(notes.begin(), notes.end(), m_position - 0.4,
            [](const VisualNote& n, double t) { return n.start < t; });
        for (; it != notes.end() && it->start <= m_position; ++it) {
            if ((it->percussion || includePitched) && (filter.staff < 0 || it->staff == filter.staff)) {
                hits.append(QVariantMap { { "pitch", it->pitch }, { "age", m_position - it->start } });
            }
        }
    }
    return hits;
}

QVariantList FermataViewModel::trumpetNotes() const
{
    QVariantList result;
    std::set<int> seen;
    for (const auto& n : m_visible) {
        if (n.percussion || n.start > m_position || n.end <= m_position || !seen.insert(n.pitch).second) { continue; }
        const auto f = ::mu::fermata::InstrumentLab::trumpet(n.pitch, n.writtenOffset);
        result.append(QVariantMap { { "pitch", n.pitch }, { "written", n.pitch + n.writtenOffset },
                                   { "valves", f.valves }, { "partial", f.partial } });
    }
    return result;
}

QVariantList FermataViewModel::fluteNotes() const
{
    QVariantList result;
    std::set<int> seen;
    for (const auto& n : m_visible) {
        if (n.percussion || n.start > m_position || n.end <= m_position || !seen.insert(n.pitch).second) { continue; }
        result.append(QVariantMap { { "pitch", n.pitch }, { "written", n.pitch + n.writtenOffset },
            { "keys", ::mu::fermata::InstrumentLab::fluteKeys(n.pitch + n.writtenOffset) } });
    }
    return result;
}

QString FermataViewModel::saveCode(const QUrl& url) const
{
    if (!url.isLocalFile() || m_code.isEmpty()) { return {}; }
    QSaveFile file(url.toLocalFile());
    const auto bytes = m_code.toUtf8();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        return {};
    }
    // Ruby single quotes keep interpolation in user-supplied filenames inert.
    QString path = QDir::fromNativeSeparators(url.toLocalFile());
    path.replace("\\", "\\\\").replace("'", "\\'");
    return QStringLiteral("run_file '%1'").arg(path);
}

int FermataViewModel::activeCodeLine() const
{
    for (const auto& line : m_activeCodeLines) {
        const int index = line.toInt();
        if (size_t(index) >= m_codeTracks.size()) {
            continue;
        }
        if (m_selectedTrack == 0 || (m_selectedTrack < int(m_filters.size())
            && m_codeTracks[size_t(index)] == m_filters[size_t(m_selectedTrack)].track - 1)) {
            return index;
        }
    }
    return -1;
}

void FermataViewModel::updateCodeLines(bool force)
{
    QVariantList result;
    for (int index : m_codeLinesByTrack.active(m_position)) {
        if (!result.contains(index)) { result.append(index); }
    }
    if (force || result != m_activeCodeLines) {
        m_activeCodeLines = std::move(result);
        emit activeCodeChanged();
    }
}

QVariantList FermataViewModel::instrumentPositions(int instrument, int strings, int frets) const
{
    QVariantList result;
    if (instrument < 0 || instrument > 3) { return result; }
    std::vector<int> pitches;
    for (const auto& n : m_visible) {
        if (!n.percussion && n.start <= m_position && n.end > m_position && std::find(pitches.begin(), pitches.end(), n.pitch) == pitches.end()) {
            pitches.push_back(n.pitch);
        }
    }
    std::sort(pitches.begin(), pitches.end());
    auto& cache = m_fingeringCache[size_t(instrument)];
    if (cache.pitches == pitches && cache.strings == strings && cache.frets == frets) { return cache.positions; }
    const auto positions = ::mu::fermata::InstrumentLab::resolve(static_cast<::mu::fermata::Instrument>(instrument),
                                                                pitches, frets, cache.previous, strings);
    int sum = 0, count = 0;
    for (const auto& p : positions) {
        result.append(QVariantMap { { "pitch", p.pitch }, { "stringIndex", p.stringIndex }, { "semitones", p.semitones } });
        if (p.stringIndex >= 0 && p.semitones > 0) { sum += p.semitones; ++count; }
    }
    if (count) { cache.previous = int(std::lround(double(sum) / count)); }
    cache.strings = strings; cache.frets = frets; cache.pitches = std::move(pitches); cache.positions = result;
    return result;
}

bool FermataViewModel::captureFourierFrame()
{
    if (!m_running.load()) { return false; }
    m_captureRequested.store(true);
    m_captureTimer.start();
    return true;
}

bool FermataViewModel::wantsCapture() const
{
    return enabled() && m_playing && (setting("waveform").toBool() || setting("spectrum").toBool());
}

void FermataViewModel::updateCapture()
{
    const bool capture = wantsCapture();
    if (capture && !m_running.load()) {
        readCaptureSettings();
        const auto source = modularity::globalIoc()->resolve<::mu::fermata::FermataAudioCapture>("appshell");
        m_reader = source ? source->buffer.subscribe() : nullptr;
        if (m_reader) {
            m_running.store(true);
            m_worker = std::thread([this]() { analysisLoop(); });
        } else if (source) {
            qWarning("Fermata visualization unavailable: all audio reader slots are occupied");
        }
    } else if (!capture) {
        stopWorker();
        if (!enabled() || (!setting("waveform").toBool() && !setting("spectrum").toBool())) {
            m_analysis = {};
            m_fourierAnalysis = {};
            emit liveFourierFrameCleared();
        }
    }
    m_position = playbackController()->playbackPosition().raw();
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
        if (m_worker.joinable()) {
            m_worker.join();
        }
    }
    m_reader.reset();
    if (m_captureTimer.isActive()) {
        m_captureTimer.stop();
        emit fourierCaptureFailed();
    }
    std::lock_guard<std::mutex> lock(m_snapshotMutex);
    m_pendingReady = false;
    m_captureRequested.store(false);
}

void FermataViewModel::resetCapture()
{
    if (m_reader) {
        m_reader->reset();
    }
    m_captureRequested.store(false);
    if (m_captureTimer.isActive()) {
        m_captureTimer.stop();
        emit fourierCaptureFailed();
    }
    {
        std::lock_guard<std::mutex> lock(m_snapshotMutex);
        m_pendingReady = false;
    }
    m_fingeringCache = {};
    m_analysis = {};
    m_fourierAnalysis = {};
    emit liveFourierFrameCleared();
}

void FermataViewModel::analysisLoop()
{
    ::mu::fermata::VisualizationBuffer::Packet packet;
    constexpr size_t CAPACITY = 131072;
    std::vector<float> left(CAPACITY), right(CAPACITY), mono;
    size_t written = 0;
    uint64_t nextFrame = 0, generation = 0;
    size_t channels = 0;
    double rate = 0.0;
    double lastPitch = 0.0;
    int stablePitch = 0;
    int size = 8192;
    int channel = m_channel.load();
    mu::fermata::AudioAnalysis analyzer(size);
    std::vector<float> smoothed, peaks;
    auto nextAnalysis = std::chrono::steady_clock::now();
    auto nextFourierFrame = nextAnalysis;

    while (m_running.load(std::memory_order_acquire)) {
        bool received = false;
        while (m_running.load(std::memory_order_relaxed) && m_reader->pop(packet)) {
            if (!(packet.sampleRate >= 8000 && packet.sampleRate <= 384000)) {
                continue;
            }
            if (packet.generation != m_reader->generation()) { continue; }
            if (rate != packet.sampleRate || generation != packet.generation
                || nextFrame != packet.firstFrame || channels != packet.channels) {
                generation = packet.generation;
                channels = packet.channels;
                rate = packet.sampleRate;
                written = 0;
                smoothed.clear();
                peaks.clear();
                lastPitch = 0.0;
                stablePitch = 0;
            }
            nextFrame = packet.firstFrame + packet.frames;
            for (size_t i = 0; i < packet.frames; ++i) {
                left[written % CAPACITY] = std::isfinite(packet.left[i]) ? packet.left[i] : 0.0f;
                right[written % CAPACITY] = std::isfinite(packet.right[i]) ? packet.right[i] : 0.0f;
                ++written;
            }
            received = true;
        }
        const auto now = std::chrono::steady_clock::now();
        const int requestedSize = m_fftSize.load();
        const int requestedChannel = m_channel.load();
        if (requestedSize != size || requestedChannel != channel) {
            if (requestedSize != size) {
                size = requestedSize;
                analyzer.setSize(size);
            }
            channel = requestedChannel;
            smoothed.clear();
            peaks.clear();
            lastPitch = 0.0;
            stablePitch = 0;
            nextFourierFrame = now;
        }
        if (received && rate >= 8000 && written >= static_cast<size_t>(size) && now >= nextAnalysis) {
            const size_t waveCount = std::min(CAPACITY, static_cast<size_t>(rate * m_waveMs.load() / 1000.0));
            const size_t analysisCount = std::max({ waveCount + size_t(2048), size_t(8192), size_t(rate * 0.18) });
            const size_t count = std::max(static_cast<size_t>(size), std::min({ written, analysisCount, CAPACITY }));
            mono.resize(count);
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
            if (generation != m_reader->generation()) { continue; }
            snapshot.requestedCapture = m_captureRequested.exchange(false);
            if (snapshot.requestedCapture || now >= nextFourierFrame) {
                snapshot.captured.assign(mono.end() - size, mono.end());
                std::vector<std::complex<double>> input(snapshot.captured.begin(), snapshot.captured.end());
                snapshot.coefficients = ::mu::fermata::FourierStudio::transform(std::move(input), false);
                const auto keep = ::mu::fermata::FourierStudio::strongestBins(snapshot.coefficients, 32);
                snapshot.reconstructed = ::mu::fermata::FourierStudio::reconstruct(snapshot.coefficients, keep);
                snapshot.reconstructionMetrics = ::mu::fermata::FourierStudio::compare(snapshot.captured, snapshot.reconstructed);
                snapshot.spectralPeaks = ::mu::fermata::FourierStudio::spectralPeaks(snapshot.coefficients, rate, 16);
                nextFourierFrame = now + std::chrono::milliseconds(160);
            }
            {
                std::lock_guard<std::mutex> lock(m_snapshotMutex);
                // Keep an explicit capture until the UI has consumed it.
                if (generation == m_reader->generation() && (!m_pendingReady || !m_pending.requestedCapture)) {
                    m_pending = std::move(snapshot);
                    m_pendingReady = true;
                }
            }
            nextAnalysis = now + std::chrono::milliseconds(40);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}
