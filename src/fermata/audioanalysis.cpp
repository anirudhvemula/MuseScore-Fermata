// SPDX-License-Identifier: GPL-3.0-only
#include "audioanalysis.h"

#include <limits>

using namespace mu::fermata;

static constexpr double PI = 3.14159265358979323846;

void AudioAnalysis::setSize(size_t size)
{
    if (size < 2048 || size > 16384 || (size & (size - 1)) != 0) {
        return;
    }
    m_size = size;
    m_window.resize(size);
    m_fft.resize(size);
    m_difference.resize(1025);
    m_windowSum = 0.0;
    for (size_t i = 0; i < size; ++i) {
        m_window[i] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * PI * i / (size - 1)));
        m_windowSum += m_window[i];
    }
}

void AudioAnalysis::fft()
{
    for (size_t i = 1, j = 0; i < m_size; ++i) {
        size_t bit = m_size >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(m_fft[i], m_fft[j]);
        }
    }
    for (size_t length = 2; length <= m_size; length <<= 1) {
        const auto step = std::polar(1.0f, static_cast<float>(-2.0 * PI / length));
        for (size_t start = 0; start < m_size; start += length) {
            std::complex<float> phase(1.0f, 0.0f);
            for (size_t j = 0; j < length / 2; ++j) {
                const auto even = m_fft[start + j];
                const auto odd = m_fft[start + j + length / 2] * phase;
                m_fft[start + j] = even + odd;
                m_fft[start + j + length / 2] = even - odd;
                phase *= step;
            }
        }
    }
}

Analysis AudioAnalysis::analyze(const std::vector<float>& samples, double sampleRate)
{
    Analysis result;
    if (!m_size || samples.size() < m_size || sampleRate < 8000.0) {
        return result;
    }
    const size_t offset = samples.size() - m_size;
    double mean = 0.0;
    for (size_t i = 0; i < m_size; ++i) {
        mean += samples[offset + i];
    }
    mean /= m_size;
    double energy = 0.0;
    for (size_t i = 0; i < m_size; ++i) {
        const float value = samples[offset + i] - static_cast<float>(mean);
        energy += value * value;
        m_fft[i] = value * m_window[i];
    }
    fft();
    result.spectrumDb.resize(m_size / 2 + 1, -90.0f);
    for (size_t i = 1; i <= m_size / 2; ++i) {
        const double amplitude = std::abs(m_fft[i]) * (i == m_size / 2 ? 1.0 : 2.0) / m_windowSum;
        result.spectrumDb[i] = static_cast<float>(std::max(-90.0, 20.0 * std::log10(std::max(amplitude, 1e-12))));
    }
    if (energy / m_size < 1e-6) {
        return result;
    }

    // YIN cumulative mean normalized difference on a downsampled recent window.
    const size_t stride = std::max<size_t>(1, static_cast<size_t>(sampleRate / 12000.0));
    const double rate = sampleRate / stride;
    const size_t count = std::min<size_t>(m_size / stride, 2048);
    const size_t maxLag = std::min({ size_t(1024), count / 2, static_cast<size_t>(rate / 65.0) });
    const size_t minLag = std::max<size_t>(2, static_cast<size_t>(rate / 1400.0));
    if (maxLag <= minLag + 2) {
        return result;
    }
    const size_t first = samples.size() - count * stride;
    double sum = 0.0;
    m_difference[0] = 1.0;
    for (size_t lag = 1; lag <= maxLag; ++lag) {
        double difference = 0.0;
        for (size_t i = 0; i < count - maxLag; ++i) {
            const double delta = samples[first + i * stride] - samples[first + (i + lag) * stride];
            difference += delta * delta;
        }
        sum += difference;
        m_difference[lag] = sum > 1e-15 ? difference * lag / sum : 1.0;
    }
    size_t best = 0;
    for (size_t lag = minLag; lag < maxLag; ++lag) {
        if (m_difference[lag] < 0.10 && m_difference[lag] <= m_difference[lag - 1]
            && m_difference[lag] < m_difference[lag + 1]) {
            best = lag;
            break;
        }
    }
    if (!best) {
        return result;
    }
    const double a = m_difference[best - 1];
    const double b = m_difference[best];
    const double c = m_difference[best + 1];
    const double denominator = a - 2.0 * b + c;
    const double correction = std::abs(denominator) > 1e-12 ? 0.5 * (a - c) / denominator : 0.0;
    const double pitch = rate / (best + std::clamp(correction, -0.5, 0.5));
    // A chord can produce a convincing common period. Require energy at the
    // proposed fundamental and reject substantial energy between harmonics.
    const double binWidth = sampleRate / m_size;
    double totalPower = 0.0, harmonicPower = 0.0, fundamentalPower = 0.0;
    for (size_t i = 1; i <= m_size / 2; ++i) {
        const double hz = i * binWidth;
        const double power = std::norm(m_fft[i]);
        totalPower += power;
        const int harmonic = static_cast<int>(std::round(hz / pitch));
        const double tolerance = std::max(2.5 * binWidth, pitch * 0.015);
        if (harmonic >= 1 && std::abs(hz - harmonic * pitch) <= tolerance) {
            harmonicPower += power;
            if (harmonic == 1) {
                fundamentalPower += power;
            }
        }
    }
    if (totalPower <= 0.0 || harmonicPower < totalPower * 0.85 || fundamentalPower < totalPower * 0.01) {
        return result;
    }
    result.fundamental = pitch;
    result.confidence = 1.0 - b;
    return result;
}
