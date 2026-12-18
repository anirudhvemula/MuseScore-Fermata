// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QThreadPool>
#include <map>
#include <set>
#include "engraving/types/types.h"
#include "fermata/sonicpigenerator.h"
#include <QUrl>
#include <QVariant>
#include <qqmlintegration.h>

#include <atomic>
#include <array>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <complex>

#include "async/asyncable.h"
#include "modularity/ioc.h"
#include "project/iprojectsession.h"
#include "playback/iplaybackcontroller.h"
#include "notation/inotation_fwd.h"
#include "notation/types/viewmode.h"
#include "fermata/audioanalysis.h"
#include "fermata/codelinetimeline.h"
#include "fermata/fourierstudio.h"
#include "fermata/visualizationbuffer.h"

namespace mu::appshell {
struct VisualNote {
    double start = 0.0;
    double end = 0.0;
    int pitch = 0;
    int color = 0;
    int track = 0;
    int staff = 0;
    bool percussion = false;
    int writtenOffset = 0;
};

struct VisualAnalysis {
    std::vector<float> wave;
    std::vector<float> spectrum;
    std::vector<float> peaks;
    double sampleRate = 0.0;
    double fundamental = 0.0;
    int fftSize = 0;
    std::vector<float> captured;
    std::vector<std::complex<double>> coefficients;
    std::vector<float> reconstructed;
    std::vector<::mu::fermata::SpectralPeak> spectralPeaks;
    ::mu::fermata::ReconstructionMetrics reconstructionMetrics;
    bool requestedCapture = false;
};

class FermataViewModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool enabled READ enabled NOTIFY settingsChanged)
    Q_PROPERTY(bool codeVisible READ codeVisible WRITE setCodeVisible NOTIFY codeVisibleChanged)
    Q_PROPERTY(double position READ position NOTIFY frameChanged)
    Q_PROPERTY(QStringList tracks READ tracks NOTIFY tracksChanged)
    Q_PROPERTY(int selectedTrack READ selectedTrack WRITE setSelectedTrack NOTIFY tracksChanged)
    Q_PROPERTY(double horizontal READ horizontal NOTIFY settingsChanged)
    Q_PROPERTY(double leftVertical READ leftVertical NOTIFY settingsChanged)
    Q_PROPERTY(double rightVertical READ rightVertical NOTIFY settingsChanged)
    Q_PROPERTY(int revision READ revision NOTIFY settingsChanged)

    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<playback::IPlaybackController> playbackController = { this };

public:
    explicit FermataViewModel(QObject* parent = nullptr);
    ~FermataViewModel() override;

    bool enabled() const;
    bool codeVisible() const { return m_codeVisible; }
    void setCodeVisible(bool visible);
    double position() const { return m_position; }
    QStringList tracks() const { return m_tracks; }
    int selectedTrack() const { return m_selectedTrack; }
    void setSelectedTrack(int index);
    double horizontal() const;
    double leftVertical() const;
    double rightVertical() const;
    int revision() const { return m_revision; }

    Q_INVOKABLE void init();
    Q_INVOKABLE QVariant setting(const QString& name) const;
    Q_INVOKABLE void setSetting(const QString& name, const QVariant& value);
    Q_INVOKABLE void saveLayout(double horizontal, double left, double right);
    Q_INVOKABLE void resetLayout();
    Q_INVOKABLE void audition(int pitch);
    QString sonicPiCode() const { return m_code; }
    Q_INVOKABLE QVariantList instrumentPositions(int instrument, int strings, int frets) const;
    Q_INVOKABLE bool captureFourierFrame();
    Q_INVOKABLE QString saveCode(const QUrl& url) const;
    Q_INVOKABLE int automaticInstrument() const;
    Q_INVOKABLE QVariantList drumHits(bool includePitched = false) const;
    Q_INVOKABLE QVariantList trumpetNotes() const;
    Q_INVOKABLE QVariantList fluteNotes() const;
    Q_PROPERTY(QString code READ sonicPiCode NOTIFY codeChanged)
    Q_PROPERTY(int activeCodeLine READ activeCodeLine NOTIFY activeCodeChanged)
    Q_PROPERTY(QVariantList activeCodeLines READ activeCodeLines NOTIFY activeCodeChanged)
    int activeCodeLine() const;
    QVariantList activeCodeLines() const { return m_activeCodeLines; }

    const std::vector<VisualNote>& visibleNotes() const { return m_visible; }
    const VisualAnalysis& analysis() const { return m_analysis; }
    const VisualAnalysis& fourierAnalysis() const { return m_fourierAnalysis; }
    double lookAhead() const;

signals:
    void settingsChanged();
    void tracksChanged();
    void frameChanged();
    void codeChanged();
    void codeVisibleChanged();
    void activeCodeChanged();
    void fourierFrameCaptured();
    void fourierCaptureFailed();
    void liveFourierFrameUpdated();
    void liveFourierFrameCleared();

private:
    void notationChanged();
    void applyViewMode();
    void rebuildNotes();
    void rebuildCode();
    void updateFrame();
    void updateCodeLines(bool force = false);
    void updateCapture();
    void settingsUpdated();
    void readCaptureSettings();
    void resetCapture();
    void analysisLoop();
    void stopWorker();
    bool wantsCapture() const;

    QTimer m_timer;
    QTimer m_captureTimer;
    notation::INotationPtr m_notation;
    bool m_initialized = false;
    bool m_playing = false;
    double m_position = 0.0;

    double m_maxDuration = 0.0;
    int m_selectedTrack = 0;
    int m_revision = 0;
    QStringList m_tracks;
    struct TrackFilter {
        int track = 0;
        int staff = -1;
        int auditionStaff = -1;
        engraving::InstrumentTrackId identity;
    };
    std::vector<TrackFilter> m_filters;
    std::vector<int> m_instrumentTypes;
    struct FingeringCache {
        int previous = 0;
        int strings = 0;
        int frets = 0;
        std::vector<int> pitches;
        QVariantList positions;
    };
    mutable std::array<FingeringCache, 4> m_fingeringCache;
    struct TrackNotes {
        int index = 0;
        double maxDuration = 0;
        std::set<int> staves;
        std::vector<VisualNote> visual;
        std::vector<::mu::fermata::SonicPiNote> script;
    };
    std::map<engraving::InstrumentTrackId, std::shared_ptr<const TrackNotes>> m_notes;
    engraving::InstrumentTrackIdSet m_changedTracks;
    QTimer m_editTimer;
    QThreadPool m_scriptPool;
    uint64_t m_scriptRevision = 0;
    std::vector<VisualNote> m_visible;
    std::atomic<bool> m_running { false };
    std::atomic<int> m_fftSize { 8192 };
    std::atomic<int> m_waveMs { 30 };
    std::atomic<int> m_channel { 0 };
    std::atomic<bool> m_triggered { true };
    std::atomic<bool> m_captureRequested { false };
    QString m_code;
    bool m_codeVisible = false;
    std::vector<int> m_codeTracks;
    ::mu::fermata::CodeLineTimeline m_codeLinesByTrack;
    QVariantList m_activeCodeLines;
    std::thread m_worker;
    std::unique_ptr<::mu::fermata::VisualizationBuffer::Reader> m_reader;
    std::mutex m_snapshotMutex;
    VisualAnalysis m_pending;
    bool m_pendingReady = false;
    VisualAnalysis m_analysis;
    VisualAnalysis m_fourierAnalysis;
};
}
