// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <qqmlintegration.h>

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

#include "async/asyncable.h"
#include "modularity/ioc.h"
#include "project/iprojectsession.h"
#include "playback/iplaybackcontroller.h"
#include "notation/inotation_fwd.h"
#include "notation/types/viewmode.h"
#include "fermata/audioanalysis.h"

namespace mu::appshell {
struct VisualNote {
    double start = 0.0;
    double end = 0.0;
    int pitch = 0;
    int color = 0;
    int track = 0;
    int staff = 0;
};

struct VisualAnalysis {
    std::vector<float> wave;
    std::vector<float> spectrum;
    std::vector<float> peaks;
    double sampleRate = 0.0;
    double fundamental = 0.0;
    int fftSize = 0;
};

class FermataViewModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool enabled READ enabled NOTIFY settingsChanged)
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

    const std::vector<VisualNote>& visibleNotes() const { return m_visible; }
    const VisualAnalysis& analysis() const { return m_analysis; }
    double lookAhead() const;

signals:
    void settingsChanged();
    void tracksChanged();
    void frameChanged();

private:
    void notationChanged();
    void applyViewMode();
    void rebuildNotes();
    void updateFrame();
    void updateCapture();
    void settingsUpdated();
    void resetCapture();
    void analysisLoop();
    void stopWorker();
    bool wantsCapture() const;

    QTimer m_timer;
    notation::INotationPtr m_notation;
    notation::ViewMode m_previousMode = notation::ViewMode::PAGE;
    bool m_initialized = false;
    bool m_modeApplied = false;
    bool m_playing = false;
    double m_position = 0.0;
    double m_maxDuration = 0.0;
    int m_selectedTrack = 0;
    int m_revision = 0;
    QStringList m_tracks;
    struct TrackFilter {
        int track = 0;
        int staff = -1;
    };
    std::vector<TrackFilter> m_filters;
    std::vector<VisualNote> m_notes;
    std::vector<VisualNote> m_visible;
    std::atomic<bool> m_running { false };
    std::atomic<int> m_fftSize { 8192 };
    std::atomic<int> m_waveMs { 30 };
    std::atomic<int> m_channel { 0 };
    std::atomic<bool> m_triggered { true };
    std::thread m_worker;
    std::mutex m_snapshotMutex;
    VisualAnalysis m_pending;
    bool m_pendingReady = false;
    VisualAnalysis m_analysis;
};
}
