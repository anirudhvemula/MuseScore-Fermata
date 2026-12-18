// SPDX-License-Identifier: GPL-3.0-only
#include "fouriermodel.h"
#include "fermataviewmodel.h"
#include "fermata/sonicpigenerator.h"

#include <QDataStream>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <algorithm>
#include <cmath>

using namespace mu::appshell;
namespace lab = ::mu::fermata;
static constexpr double PI = 3.14159265358979323846;

FourierModel::FourierModel(QObject* parent) : QObject(parent)
{
    m_harmonics = lab::FourierStudio::preset(lab::FourierStudio::Preset::Sine, 32);
    refresh();
}

void FourierModel::setFrequency(double v) { if (std::isfinite(v)) { m_frequency = std::clamp(v, 20.0, std::min(20000.0, std::nextafter(m_rate / 2, 0.0))); refresh(); } }
void FourierModel::setGain(double v)
{
    if (std::isfinite(v)) {
        m_gain = std::clamp(v, 0.0, 1.0);
        emit changed(); // Only the export uses gain.
    }
}
void FourierModel::setMode(int v)
{
    m_mode = std::clamp(v, 0, 2);
    if ((m_mode == 1 && m_capture.empty()) || (m_mode == 2 && m_coefficients.empty())) { m_mode = 0; }
    if (m_mode == 1 && !m_capturePitched && !m_capture.empty()) { m_mode = 2; }
    refresh();
}
void FourierModel::setCutoff(int v) { m_cutoff = std::clamp(v, 0, maxCutoff()); refresh(); }
void FourierModel::setCount(int v)
{
    const size_t size = size_t(std::clamp(v, 1, 128));
    if (m_mode == 1 && m_capturePitched && size > m_harmonics.size()) {
        // Preserve edits to retained rows and recover new rows from the recording.
        const auto measured = lab::FourierStudio::extractHarmonics(m_capture, m_frequency, m_rate, size);
        if (measured.size() == size) {
            m_harmonics.insert(m_harmonics.end(), measured.begin() + m_harmonics.size(), measured.end());
        }
    }
    m_harmonics.resize(size);
    refresh();
}
void FourierModel::preset(int type)
{
    m_harmonics = lab::FourierStudio::preset(static_cast<lab::FourierStudio::Preset>(std::clamp(type, 0, 3)), m_harmonics.size());
    m_mode = 0;
    refresh();
}
void FourierModel::edit(int i, double amplitude, double degrees, bool enabled)
{
    if (i < 0 || i >= count() || !std::isfinite(amplitude) || !std::isfinite(degrees)) { return; }
    m_harmonics[size_t(i)] = { std::clamp(amplitude, 0.0, 2.0), degrees * PI / 180, enabled };
    if (m_mode != 1) { m_mode = 0; }
    refresh();
}
void FourierModel::solo(int i)
{
    if (i < 0 || i >= count()) { return; }
    for (size_t j = 0; j < m_harmonics.size(); ++j) { m_harmonics[j].enabled = int(j) == i; }
    if (m_mode != 1) { m_mode = 0; }
    refresh();
}
void FourierModel::enableAll(bool enabled)
{
    for (auto& h : m_harmonics) { h.enabled = enabled; }
    if (m_mode != 1) { m_mode = 0; }
    refresh();
}

void FourierModel::clearLiveFrame()
{
    if (!m_hasLiveFrame) { return; }
    m_hasLiveFrame = false;
    m_liveFundamental = 0;
    m_liveDisplayGain = 1;
    m_liveOriginal.clear(); m_liveReconstructed.clear(); m_liveResidual.clear(); m_livePeaks.clear();
    m_liveMetrics.clear();
    emit liveChanged();
}

// Retain the extrema of every time bucket in chronological order. A single
// point per bucket can turn a high-frequency sine into a flat line.
static QVariantList plot(const std::vector<float>& data, size_t start = 0)
{
    QVariantList out;
    const size_t length = data.size() - start;
    const size_t bins = std::min<size_t>(512, length);
    out.reserve(2 * bins);
    for (size_t i = 0; i < bins; ++i) {
        const auto a = data.begin() + start + i * length / bins;
        const auto b = data.begin() + start + (i + 1) * length / bins;
        const auto [low, high] = std::minmax_element(a, b);
        out.append(*std::min(low, high));
        if (b - a > 1) { out.append(*std::max(low, high)); }
    }
    return out;
}

void FourierModel::updateLiveFrame(FermataViewModel* model)
{
    if (!model) { return; }
    const auto& a = model->fourierAnalysis();
    if (!a.reconstructionMetrics.hasSignal || a.captured.size() != a.reconstructed.size() || a.sampleRate <= 0) {
        clearLiveFrame();
        return;
    }
    // Show the same final 30 ms of each signal, using the same scale.
    const size_t length = std::min(a.captured.size(), size_t(a.sampleRate * 0.03));
    const size_t start = a.captured.size() - length;
    double peak = 0;
    for (size_t i = a.captured.size() - length; i < a.captured.size(); ++i) {
        peak = std::max(peak, std::abs(double(a.captured[i])));
    }
    m_liveDisplayGain = std::clamp(0.8 / std::max(peak, 1e-6), 1.0, 20.0);
    m_liveOriginal.clear(); m_liveReconstructed.clear(); m_liveResidual.clear(); m_livePeaks.clear();
    std::vector<float> residual(length);
    for (size_t i = 0; i < length; ++i) {
        residual[i] = a.captured[start + i] - a.reconstructed[start + i];
    }
    m_liveOriginal = plot(a.captured, start);
    m_liveReconstructed = plot(a.reconstructed, start);
    m_liveResidual = plot(residual);
    m_liveFundamental = a.fundamental;
    for (const auto& p : a.spectralPeaks) {
        const int harmonic = m_liveFundamental > 0 ? int(std::lround(p.frequency / m_liveFundamental)) : 0;
        const bool matches = harmonic > 0 && std::abs(p.frequency - harmonic * m_liveFundamental)
            < std::min(m_liveFundamental * 0.25, std::max(a.sampleRate / a.captured.size() * 1.5, harmonic * m_liveFundamental * 0.02));
        m_livePeaks.append(QVariantMap { { "frequency", p.frequency }, { "amplitude", p.amplitude },
            { "db", 20 * std::log10(std::max(p.amplitude, 1e-9)) }, { "harmonic", matches ? harmonic : 0 } });
    }
    const auto& m = a.reconstructionMetrics;
    m_liveMetrics = tr("32 bins · RMSE %1 · SER %2 dB").arg(m.rmse, 0, 'g', 3).arg(m.signalToErrorDb, 0, 'f', 1);
    m_hasLiveFrame = true;
    emit liveChanged();
}

void FourierModel::acceptCapture(FermataViewModel* model)
{
    if (!model) { return; }
    const auto& a = model->analysis();
    if (a.coefficients.empty() || a.sampleRate <= 0) { return; }
    m_rate = a.sampleRate;
    m_capture = a.captured;
    m_coefficients = a.coefficients;
    m_cutoff = int(m_coefficients.size() / 2);
    m_capturePitched = a.fundamental > 0;
    m_frequency = std::clamp(m_capturePitched ? a.fundamental : m_frequency, 20.0,
                             std::min(20000.0, std::nextafter(m_rate / 2, 0.0)));
    if (m_capturePitched) {
        auto harmonics = lab::FourierStudio::extractHarmonics(m_capture, m_frequency, m_rate, m_harmonics.size());
        if (harmonics.size() == m_harmonics.size()) { m_harmonics = std::move(harmonics); }
    }
    m_mode = m_capturePitched ? 1 : 2;
    refresh();
}

std::vector<float> FourierModel::reconstructCapture() const
{
    std::vector<bool> keep(m_coefficients.size() / 2 + 1, false);
    std::fill_n(keep.begin(), std::min(keep.size(), size_t(m_cutoff) + 1), true);
    return lab::FourierStudio::reconstruct(m_coefficients, keep);
}

void FourierModel::refresh()
{
    m_rows.clear(); m_wave.clear(); m_original.clear(); m_residual.clear(); m_metrics.clear();
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    for (size_t i = 0; i < m_harmonics.size(); ++i) {
        const auto& h = m_harmonics[i];
        const double hz = (i + 1) * m_frequency;
        const int midi = int(std::lround(69 + 12 * std::log2(hz / 440)));
        m_rows.append(QVariantMap { { "number", int(i + 1) }, { "frequency", hz },
            { "note", QString("%1%2").arg(names[(midi % 12 + 12) % 12]).arg(int(std::floor(midi / 12.0)) - 1) },
            { "amplitude", h.amplitude }, { "phase", h.phase * 180 / PI }, { "enabled", h.enabled },
            { "db", 20 * std::log10(std::max(h.amplitude, 1e-9)) }, { "audible", hz <= m_rate / 2 } });
    }
    std::vector<float> wave;
    if (m_mode == 2 && !m_coefficients.empty()) {
        wave = reconstructCapture();
    } else {
        wave = lab::FourierStudio::synthesize(m_harmonics, m_frequency, m_rate,
                                                 m_mode == 1 && !m_capture.empty() ? m_capture.size() : 2048);
    }
    m_wave = plot(wave);
    if (!m_capture.empty() && m_capture.size() == wave.size() && m_mode != 0) {
        std::vector<float> residual(wave.size());
        for (size_t i = 0; i < wave.size(); ++i) { residual[i] = m_capture[i] - wave[i]; }
        const auto m = lab::FourierStudio::compare(m_capture, wave);
        m_original = plot(m_capture); m_residual = plot(residual);
        m_metrics = m.hasSignal ? tr("RMSE %1 · NRMSE %2 · SER %3 dB")
            .arg(m.rmse, 0, 'g', 4).arg(m.normalizedRmse, 0, 'g', 4).arg(m.signalToErrorDb, 0, 'f', 1) : tr("Silent capture");
    }
    emit changed();
}

bool FourierModel::savePreset(const QUrl& url) const
{
    if (m_mode == 2 || !url.isLocalFile()) { return false; }
    QJsonArray rows;
    for (const auto& h : m_harmonics) { rows.append(QJsonObject { { "amplitude", h.amplitude }, { "phase", h.phase }, { "enabled", h.enabled } }); }
    QSaveFile file(url.toLocalFile());
    const auto bytes = QJsonDocument(QJsonObject { { "version", 1 }, { "frequency", m_frequency }, { "gain", m_gain },
                                                  { "sampleRate", m_rate }, { "harmonics", rows } }).toJson();
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

bool FourierModel::loadPreset(const QUrl& url)
{
    QFile file(url.toLocalFile());
    if (!url.isLocalFile() || !file.open(QIODevice::ReadOnly) || file.size() > 100000) { return false; }
    const auto obj = QJsonDocument::fromJson(file.readAll()).object();
    const auto rows = obj.value("harmonics").toArray();
    if (obj.value("version").toInt() != 1 || rows.isEmpty() || rows.size() > 128) { return false; }
    const double frequency = obj.value("frequency").toDouble();
    const double gain = obj.value("gain").toDouble(-1);
    const double rate = obj.value("sampleRate").toDouble(48000);
    if ((obj.contains("sampleRate") && !obj.value("sampleRate").isDouble())
        || !std::isfinite(rate) || rate < 8000 || rate > 384000 || rate != std::floor(rate) || !std::isfinite(frequency)
        || frequency < 20 || frequency > 20000 || frequency >= rate / 2 || gain < 0 || gain > 1) { return false; }
    std::vector<lab::Harmonic> values;
    for (const auto& row : rows) {
        const auto h = row.toObject();
        if (!h.value("phase").isDouble() || (h.contains("enabled") && !h.value("enabled").isBool())) { return false; }
        const double a = h.value("amplitude").toDouble(-1), p = h.value("phase").toDouble();
        if (a < 0 || a > 2 || !std::isfinite(p)) { return false; }
        values.push_back({ a, std::remainder(p, 2 * PI), h.value("enabled").toBool(true) });
    }
    m_harmonics = std::move(values); m_frequency = frequency; m_gain = gain; m_rate = rate; m_mode = 0;
    m_capture.clear(); m_coefficients.clear(); m_cutoff = 0; m_capturePitched = false;
    refresh();
    return true;
}

bool FourierModel::exportWav(const QUrl& url) const
{
    if (!url.isLocalFile()) { return false; }
    auto samples = m_mode == 2 && !m_coefficients.empty()
        ? reconstructCapture()
        : lab::FourierStudio::synthesize(m_harmonics, m_frequency, m_rate, size_t(m_rate * 2));
    if (samples.empty()) { return false; }
    if (m_mode == 2 && !m_coefficients.empty()) {
        const size_t period = samples.size();
        const size_t length = size_t(m_rate * 2);
        // The inverse DFT is periodic over the complete block. Preserve its
        // sample alignment when repeating it to avoid overlap-induced modulation.
        samples.resize(length);
        for (size_t i = period; i < length; ++i) { samples[i] = samples[i - period]; }
    }
    const size_t fade = std::min<size_t>(256, samples.size() / 2);
    for (size_t i = 0; i < fade; ++i) {
        const float gain = float(i) / fade;
        samples[i] *= gain;
        samples[samples.size() - 1 - i] *= gain;
    }
    QSaveFile file(url.toLocalFile());
    if (!file.open(QIODevice::WriteOnly)) { return false; }
    QDataStream out(&file); out.setByteOrder(QDataStream::LittleEndian);
    auto tag = [&](const char* s) { out.writeRawData(s, 4); };
    const quint32 bytes = quint32(samples.size() * 2), rate = quint32(m_rate);
    tag("RIFF"); out << quint32(36 + bytes); tag("WAVE"); tag("fmt "); out << quint32(16) << quint16(1) << quint16(1)
        << rate << quint32(rate * 2) << quint16(2) << quint16(16); tag("data"); out << bytes;
    double peak = 1.0;
    for (float s : samples) { peak = std::max(peak, std::abs(double(s))); }
    for (float s : samples) { out << qint16(std::clamp(s * m_gain / peak, -1.0, 1.0) * 32767); }
    return out.status() == QDataStream::Ok && file.commit();
}

bool FourierModel::exportSonicPi(const QUrl& url) const
{
    if (m_mode == 2 || !url.isLocalFile()) { return false; }
    const auto script = lab::SonicPiGenerator::harmonicScript(m_harmonics, m_frequency, m_gain, m_rate);
    QSaveFile file(url.toLocalFile());
    return !script.empty() && file.open(QIODevice::WriteOnly)
        && file.write(script.data(), qint64(script.size())) == qint64(script.size()) && file.commit();
}
