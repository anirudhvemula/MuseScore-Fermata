// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <qqmlintegration.h>
#include "fermata/fourierstudio.h"
#include "fermataviewmodel.h"

namespace mu::appshell {
class FourierModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(double frequency READ frequency WRITE setFrequency NOTIFY changed)
    Q_PROPERTY(double gain READ gain WRITE setGain NOTIFY changed)
    Q_PROPERTY(int count READ count WRITE setCount NOTIFY changed)
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY changed)
    Q_PROPERTY(int cutoff READ cutoff WRITE setCutoff NOTIFY changed)
    Q_PROPERTY(int maxCutoff READ maxCutoff NOTIFY changed)
    Q_PROPERTY(bool capturePitched READ capturePitched NOTIFY changed)
    Q_PROPERTY(QVariantList harmonics READ harmonics NOTIFY changed)
    Q_PROPERTY(QVariantList waveform READ waveform NOTIFY changed)
    Q_PROPERTY(QVariantList original READ original NOTIFY changed)
    Q_PROPERTY(QVariantList residual READ residual NOTIFY changed)
    Q_PROPERTY(QString metrics READ metrics NOTIFY changed)
    Q_PROPERTY(bool hasLiveFrame READ hasLiveFrame NOTIFY liveChanged)
    Q_PROPERTY(QVariantList liveOriginal READ liveOriginal NOTIFY liveChanged)
    Q_PROPERTY(QVariantList liveReconstructed READ liveReconstructed NOTIFY liveChanged)
    Q_PROPERTY(QVariantList liveResidual READ liveResidual NOTIFY liveChanged)
    Q_PROPERTY(QVariantList livePeaks READ livePeaks NOTIFY liveChanged)
    Q_PROPERTY(QString liveMetrics READ liveMetrics NOTIFY liveChanged)
    Q_PROPERTY(double liveFundamental READ liveFundamental NOTIFY liveChanged)
    Q_PROPERTY(double liveDisplayGain READ liveDisplayGain NOTIFY liveChanged)
public:
    explicit FourierModel(QObject* parent = nullptr);
    double frequency() const { return m_frequency; }
    double gain() const { return m_gain; }
    int count() const { return int(m_harmonics.size()); }
    int mode() const { return m_mode; }
    int cutoff() const { return m_cutoff; }
    int maxCutoff() const { return int(m_coefficients.size() / 2); }
    bool capturePitched() const { return m_capturePitched; }
    void setFrequency(double value);
    void setGain(double value);
    void setCount(int value);
    void setMode(int value);
    void setCutoff(int value);
    QVariantList harmonics() const { return m_rows; }
    QVariantList waveform() const { return m_wave; }
    QVariantList original() const { return m_original; }
    QVariantList residual() const { return m_residual; }
    QString metrics() const { return m_metrics; }
    bool hasLiveFrame() const { return m_hasLiveFrame; }
    QVariantList liveOriginal() const { return m_liveOriginal; }
    QVariantList liveReconstructed() const { return m_liveReconstructed; }
    QVariantList liveResidual() const { return m_liveResidual; }
    QVariantList livePeaks() const { return m_livePeaks; }
    QString liveMetrics() const { return m_liveMetrics; }
    double liveFundamental() const { return m_liveFundamental; }
    double liveDisplayGain() const { return m_liveDisplayGain; }
    Q_INVOKABLE void updateLiveFrame(FermataViewModel* model);
    Q_INVOKABLE void clearLiveFrame();
    Q_INVOKABLE void preset(int type);
    Q_INVOKABLE void edit(int index, double amplitude, double degrees, bool enabled);
    Q_INVOKABLE void solo(int index);
    Q_INVOKABLE void enableAll(bool enabled);
    Q_INVOKABLE void acceptCapture(FermataViewModel* model);
    Q_INVOKABLE bool savePreset(const QUrl& url) const;
    Q_INVOKABLE bool loadPreset(const QUrl& url);
    Q_INVOKABLE bool exportWav(const QUrl& url) const;
    Q_INVOKABLE bool exportSonicPi(const QUrl& url) const;
signals:
    void changed();
    void liveChanged();
private:
    void refresh();
    std::vector<float> reconstructCapture() const;
    double m_frequency = 440;
    double m_gain = 0.25;
    double m_rate = 48000;
    int m_mode = 0;
    bool m_capturePitched = false;
    int m_cutoff = 1024;
    std::vector<::mu::fermata::Harmonic> m_harmonics;
    std::vector<float> m_capture;
    std::vector<std::complex<double>> m_coefficients;
    QVariantList m_rows, m_wave, m_original, m_residual;
    QString m_metrics;
    bool m_hasLiveFrame = false;
    double m_liveFundamental = 0;
    double m_liveDisplayGain = 1;
    QVariantList m_liveOriginal, m_liveReconstructed, m_liveResidual, m_livePeaks;
    QString m_liveMetrics;
};
}
