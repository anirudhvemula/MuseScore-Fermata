// SPDX-License-Identifier: GPL-3.0-only
#include "audioanalysis.h"

#include "fft.h"

using namespace mu::fermata;

using mu::fermata::detail::PI;

void AudioAnalysis::setSize(size_t size)
{
    if (size < 2048 || size > 16384 || (size & (size - 1)) != 0) {
        return;
    }
    m_size = size;
    m_window.resize(size);
    m_fft.resize(size);
    m_difference.resize(2049);
    m_windowSum = 0.0;
    for (size_t i = 0; i < size; ++i) {
        m_window[i] = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * PI * i / (size - 1)));
        m_windowSum += m_window[i];
    }
}

Analysis AudioAnalysis::analyze(const std::vector<float>& samples, double sampleRate)
{
    Analysis result;
    if (!m_size || samples.size() < m_size || !std::isfinite(sampleRate) || sampleRate < 8000.0 || sampleRate > 384000.0) {
        return result;
    }
    const size_t offset = samples.size() - m_size;
    double mean = 0.0;
    for (size_t i = 0; i < m_size; ++i) {
        if (!std::isfinite(samples[offset + i])) {
            return result;
        }
        mean += samples[offset + i];
    }
    mean /= m_size;
    double energy = 0.0;
    for (size_t i = 0; i < m_size; ++i) {
        const float value = samples[offset + i] - static_cast<float>(mean);
        energy += value * value;
        m_fft[i] = value * m_window[i];
    }
    detail::fft(m_fft);
    result.spectrumDb.resize(m_size / 2 + 1, -90.0f);
    for (size_t i = 1; i <= m_size / 2; ++i) {
        const double amplitude = std::abs(m_fft[i]) * (i == m_size / 2 ? 1.0 : 2.0) / m_windowSum;
        result.spectrumDb[i] = static_cast<float>(std::max(-90.0, 20.0 * std::log10(std::max(amplitude, 1e-12))));
    }
    if (energy / m_size < 1e-8) {
        return result;
    }

    // YIN cumulative mean normalized difference on a downsampled recent window.
    const size_t stride = std::max<size_t>(1, static_cast<size_t>(sampleRate / 24000.0));
    const double rate = sampleRate / stride;
    // Windowed sinc low-pass before decimation prevents high-frequency
    // partials from aliasing into the pitch range.
    const size_t taps = stride == 1 ? 1 : 8 * stride + 1;
    // Keep at least six samples per period at the top of the pitch range
    // on standard devices, and enough history for low B on a five-string bass.
    const size_t count = samples.size() < taps ? 0 : std::min<size_t>(1 + (samples.size() - taps) / stride, 4096);
    if (count < 4) { return result; }
    m_filtered.resize(count);
    auto& filtered = m_filtered;
    if (stride == 1) {
        for (size_t i = 0; i < count; ++i) { filtered[i] = samples[samples.size() - count + i]; }
    } else {
        if (m_kernel.size() != taps) {
            m_kernel.resize(taps);
            double norm = 0;
            const double cutoff = 0.4 / stride;
            for (size_t i = 0; i < taps; ++i) {
                const double x = double(i) - double(taps / 2);
                const double sinc = x == 0 ? 2 * cutoff : std::sin(2 * PI * cutoff * x) / (PI * x);
                m_kernel[i] = sinc * (0.5 - 0.5 * std::cos(2 * PI * i / (taps - 1)));
                norm += m_kernel[i];
            }
            for (auto& coefficient : m_kernel) { coefficient /= norm; }
        }
        const size_t first = samples.size() - ((count - 1) * stride + taps);
        for (size_t i = 0; i < count; ++i) {
            double value = 0;
            for (size_t j = 0; j < taps; ++j) { value += samples[first + i * stride + j] * m_kernel[j]; }
            filtered[i] = value;
        }
    }
    const size_t maxLag = std::min({ size_t(2048), count / 2, static_cast<size_t>(rate / 27.0) });
    const size_t minLag = std::max<size_t>(2, static_cast<size_t>(rate / 4000.0));
    if (maxLag <= minLag + 2) {
        return result;
    }
    const size_t window = std::min<size_t>(count - maxLag, std::max<size_t>(768, maxLag));
    const size_t begin = count - maxLag - window;
    double sum = 0.0;
    m_difference[0] = 1.0;
    for (size_t lag = 1; lag <= maxLag; ++lag) {
        double difference = 0.0;
        for (size_t i = begin; i < count - maxLag; ++i) {
            const double delta = filtered[i] - filtered[i + lag];
            difference += delta * delta;
        }
        sum += difference;
        m_difference[lag] = sum > 1e-15 ? difference * lag / sum : 1.0;
    }
    size_t best = 0;
    for (size_t lag = minLag; lag < maxLag; ++lag) {
        if (m_difference[lag] < (lag < 10 ? 0.16 : 0.10) && m_difference[lag] <= m_difference[lag - 1]
            && m_difference[lag] < m_difference[lag + 1]) {
            best = lag;
            break;
        }
    }
    if (!best) {
        return result;
    }
    // Refine the unnormalized minimum at the device rate. Interpolating
    // the cumulative-mean curve shifts short periods systematically sharp.
    const size_t center = best * stride;
    const size_t firstLag = center - stride;
    const size_t lastLag = center + stride;
    const size_t length = std::min<size_t>(2048, samples.size() - lastLag - 1);
    auto differenceAt = [&](size_t lag) {
        double value = 0.0;
        for (size_t i = samples.size() - length; i < samples.size(); ++i) {
            const double d = double(samples[i]) - samples[i - lag];
            value += d * d;
        }
        return value;
    };
    size_t period = center;
    double minimum = differenceAt(period);
    for (size_t lag = firstLag; lag <= lastLag; ++lag) {
        const double d = differenceAt(lag);
        if (d < minimum) { minimum = d; period = lag; }
    }
    const double a = differenceAt(period - 1);
    const double c = differenceAt(period + 1);
    const double curvature = a - 2.0 * minimum + c;
    const double correction = curvature > 1e-15 ? std::clamp(0.5 * (a - c) / curvature, -0.5, 0.5) : 0.0;
    const double pitch = sampleRate / (period + correction);
    if (!std::isfinite(minimum) || !std::isfinite(pitch) || pitch > 4050.0) { return result; }
    // A chord can produce a convincing common period. Require energy at the
    // proposed fundamental and reject substantial energy between harmonics.
    size_t validationSize = m_size;
    while (validationSize < samples.size() && validationSize < 16384
           && double(validationSize) < 8 * sampleRate / pitch
           && validationSize * 2 <= samples.size()) {
        validationSize *= 2;
    }
    if (validationSize != m_size) {
        if (m_validationWindow.size() != validationSize) {
            m_validationWindow.resize(validationSize);
            for (size_t i = 0; i < validationSize; ++i) {
                m_validationWindow[i] = float(0.5 - 0.5 * std::cos(2 * PI * i / (validationSize - 1)));
            }
        }
        m_validation.resize(validationSize);
        double validationMean = 0;
        for (size_t i = samples.size() - validationSize; i < samples.size(); ++i) { validationMean += samples[i]; }
        // Older samples can lie outside the display window checked above.
        // Keep the valid spectrum, but don't infer a pitch from bad history.
        if (!std::isfinite(validationMean)) {
            return result;
        }
        validationMean /= validationSize;
        for (size_t i = 0; i < validationSize; ++i) {
            m_validation[i] = (samples[samples.size() - validationSize + i] - float(validationMean)) * m_validationWindow[i];
        }
        detail::fft(m_validation);
    }
    const auto& spectrum = validationSize == m_size ? m_fft : m_validation;
    const double binWidth = sampleRate / validationSize;
    double totalPower = 0.0, harmonicPower = 0.0, fundamentalPower = 0.0, secondPower = 0.0, thirdPower = 0.0;
    for (size_t i = 1; i <= validationSize / 2; ++i) {
        const double hz = i * binWidth;
        const double power = std::norm(spectrum[i]);
        totalPower += power;
        const int harmonic = static_cast<int>(std::round(hz / pitch));
        const double tolerance = std::min(pitch * 0.25, std::max(1.5 * binWidth, harmonic * pitch * 0.02));
        if (harmonic >= 1 && std::abs(hz - harmonic * pitch) <= tolerance) {
            harmonicPower += power;
            if (harmonic == 1) {
                fundamentalPower += power;
            }
            if (harmonic == 2) { secondPower += power; }
            if (harmonic == 3) { thirdPower += power; }
        }
    }
    if (!std::isfinite(totalPower) || totalPower <= 0.0 || harmonicPower < totalPower * 0.70
        || (fundamentalPower < totalPower * 0.001 && std::min(secondPower, thirdPower) < totalPower * 0.005)) {
        return result;
    }
    result.fundamental = pitch;
    const double interpolated = m_difference[best] - 0.125 * std::pow(m_difference[best + 1] - m_difference[best - 1], 2)
                                / std::max(1e-15, m_difference[best - 1] + m_difference[best + 1] - 2.0 * m_difference[best]);
    result.confidence = std::clamp(1.0 - interpolated, 0.0, 1.0);
    return result;
}
