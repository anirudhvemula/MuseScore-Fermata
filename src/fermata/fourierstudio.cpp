// SPDX-License-Identifier: GPL-3.0-only
#include "fourierstudio.h"
#include "fft.h"

#include <algorithm>
#include <cmath>

using namespace mu::fermata;
using mu::fermata::detail::PI;

std::vector<Harmonic> FourierStudio::preset(Preset type, size_t count)
{
    std::vector<Harmonic> result(std::min(count, MAX_HARMONICS));
    for (size_t i = 0; i < result.size(); ++i) {
        const double n = double(i + 1);
        auto& h = result[i];
        h.enabled = true;
        switch (type) {
        case Preset::Sine: h.amplitude = i == 0 ? 1.0 : 0.0; break;
        case Preset::Square: h.amplitude = i % 2 == 0 ? 4.0 / (PI * n) : 0.0; break;
        case Preset::Saw:
            h.amplitude = 2.0 / (PI * n);
            h.phase = i % 2 ? PI : 0.0;
            break;
        case Preset::Triangle:
            h.amplitude = i % 2 == 0 ? 8.0 / (PI * PI * n * n) : 0.0;
            h.phase = i % 4 == 2 ? PI : 0.0;
            break;
        }
    }
    return result;
}

std::vector<float> FourierStudio::synthesize(const std::vector<Harmonic>& harmonics, double fundamental,
                                             double sampleRate, size_t frames, double startPhase, double dc)
{
    if (!std::isfinite(fundamental) || !std::isfinite(sampleRate) || !std::isfinite(startPhase)
        || !std::isfinite(dc) || fundamental <= 0 || sampleRate <= 0 || fundamental >= sampleRate / 2) {
        return {};
    }
    std::vector<float> result(frames, float(dc));
    const double step = 2 * PI * fundamental / sampleRate;
    for (size_t i = 0; i < std::min(harmonics.size(), MAX_HARMONICS); ++i) {
        const auto& h = harmonics[i];
        const double n = double(i + 1);
        if (!h.enabled || !std::isfinite(h.amplitude) || !std::isfinite(h.phase) || n * fundamental > sampleRate / 2) {
            continue;
        }
        for (size_t j = 0; j < frames; ++j) {
            result[j] += float(h.amplitude * std::sin(n * (startPhase + step * double(j)) + h.phase));
        }
    }
    return result;
}

std::vector<Harmonic> FourierStudio::extractHarmonics(const std::vector<float>& samples, double fundamental,
                                                       double sampleRate, size_t count)
{
    if (samples.size() < 3 || !std::isfinite(fundamental) || !std::isfinite(sampleRate)
        || fundamental <= 0 || sampleRate <= 0) { return {}; }
    std::vector<double> window(samples.size());
    double mean = 0;
    for (float sample : samples) { mean += sample; }
    if (!std::isfinite(mean)) { return {}; }
    mean /= samples.size();
    double sum = 0;
    for (size_t j = 0; j < window.size(); ++j) {
        window[j] = 0.5 - 0.5 * std::cos(2 * PI * j / (window.size() - 1));
        sum += window[j];
    }
    std::vector<Harmonic> result(std::min(count, MAX_HARMONICS));
    for (size_t i = 0; i < result.size(); ++i) {
        const double hz = (i + 1) * fundamental;
        if (hz > sampleRate / 2) { continue; }
        std::complex<double> c {};
        const auto step = std::polar(1.0, -2 * PI * hz / sampleRate);
        std::complex<double> phase(1, 0);
        for (size_t j = 0; j < samples.size(); ++j) {
            c += (double(samples[j]) - mean) * window[j] * phase;
            phase *= step;
        }
        const double factor = std::abs(hz - sampleRate / 2) < 1e-8 ? 1 : 2;
        result[i] = { factor * std::abs(c) / sum, std::remainder(std::arg(c) + PI / 2, 2 * PI), true };
    }
    return result;
}

std::vector<std::complex<double>> FourierStudio::transform(std::vector<std::complex<double>> input, bool inverse)
{
    const size_t n = input.size();
    if (!n || (n & (n - 1))) {
        return {};
    }
    detail::fft(input, inverse);
    return input;
}

std::vector<float> FourierStudio::reconstruct(const std::vector<std::complex<double>>& coefficients,
                                               const std::vector<bool>& keepPositiveBins)
{
    const size_t n = coefficients.size();
    if (!n || (n & (n - 1)) || keepPositiveBins.size() != n / 2 + 1) { return {}; }
    std::vector<std::complex<double>> selected(n);
    if (keepPositiveBins[0]) { selected[0] = coefficients[0].real(); }
    for (size_t i = 1; i <= n / 2; ++i) {
        if (!keepPositiveBins[i]) { continue; }
        if (i == n - i) { selected[i] = coefficients[i].real(); }
        else { selected[i] = coefficients[i]; selected[n - i] = std::conj(coefficients[i]); }
    }
    detail::fft(selected, true);
    std::vector<float> result(n);
    for (size_t i = 0; i < n; ++i) { result[i] = float(selected[i].real()); }
    return result;
}

std::vector<bool> FourierStudio::strongestBins(const std::vector<std::complex<double>>& coefficients, size_t count)
{
    const size_t n = coefficients.size();
    if (!n || (n & (n - 1))) { return {}; }
    std::vector<bool> keep(n / 2 + 1, false);
    // Validate before sorting. A NaN would break the comparator's ordering.
    std::vector<size_t> bins(n / 2 + 1);
    for (size_t i = 0; i < bins.size(); ++i) {
        if (!std::isfinite(coefficients[i].real()) || !std::isfinite(coefficients[i].imag())) { return {}; }
        bins[i] = i;
    }
    count = std::min(count, bins.size());
    // Only interior positive bins have a separate conjugate at n - i.
    const auto energy = [&](size_t i) {
        return std::norm(coefficients[i]) * (i == 0 || i == n / 2 ? 1 : 2);
    };
    std::partial_sort(bins.begin(), bins.begin() + count, bins.end(), [&](size_t a, size_t b) {
        const double pa = energy(a);
        const double pb = energy(b);
        return pa == pb ? a < b : pa > pb;
    });
    for (size_t i = 0; i < count; ++i) { keep[bins[i]] = true; }
    return keep;
}

std::vector<SpectralPeak> FourierStudio::spectralPeaks(const std::vector<std::complex<double>>& coefficients,
                                                       double sampleRate, size_t count)
{
    const size_t n = coefficients.size();
    if (n < 4 || (n & (n - 1)) || !std::isfinite(sampleRate) || sampleRate <= 0) { return {}; }
    std::vector<SpectralPeak> peaks;
    double maximum = 0;
    for (size_t i = 0; i <= n / 2; ++i) {
        const double magnitude = std::abs(coefficients[i]);
        if (!std::isfinite(magnitude)) { return {}; }
        if (i > 0) { maximum = std::max(maximum, magnitude); }
    }
    if (maximum < 1e-9) { return {}; }
    for (size_t i = 1; i <= n / 2; ++i) {
        const double center = std::abs(coefficients[i]);
        if (center < maximum * 0.001 || center <= std::abs(coefficients[i - 1])
            || (i < n / 2 && center < std::abs(coefficients[i + 1]))) { continue; }
        double offset = 0;
        if (i < n / 2) {
            const double left = std::log(std::max(1e-20, std::abs(coefficients[i - 1])));
            const double mid = std::log(std::max(1e-20, center));
            const double right = std::log(std::max(1e-20, std::abs(coefficients[i + 1])));
            const double denominator = left - 2 * mid + right;
            if (std::abs(denominator) > 1e-12) { offset = std::clamp(0.5 * (left - right) / denominator, -0.5, 0.5); }
        }
        peaks.push_back({ (double(i) + offset) * sampleRate / n, center * (i == n / 2 ? 1 : 2) / n });
    }
    std::sort(peaks.begin(), peaks.end(), [](const SpectralPeak& a, const SpectralPeak& b) { return a.amplitude > b.amplitude; });
    if (peaks.size() > count) { peaks.resize(count); }
    std::sort(peaks.begin(), peaks.end(), [](const SpectralPeak& a, const SpectralPeak& b) { return a.frequency < b.frequency; });
    return peaks;
}

ReconstructionMetrics FourierStudio::compare(const std::vector<float>& original, const std::vector<float>& reconstruction)
{
    ReconstructionMetrics m;
    if (original.empty() || original.size() != reconstruction.size()) { return m; }
    double signal = 0, error = 0, retained = 0;
    for (size_t i = 0; i < original.size(); ++i) {
        const double delta = double(original[i]) - reconstruction[i];
        signal += double(original[i]) * original[i];
        error += delta * delta;
        retained += double(reconstruction[i]) * reconstruction[i];
    }
    m.rmse = std::sqrt(error / original.size());
    m.hasSignal = signal > 1e-20;
    if (m.hasSignal) {
        m.normalizedRmse = std::sqrt(error / signal);
        m.signalToErrorDb = 10 * std::log10(signal / std::max(error, 1e-20));
        m.retainedEnergyPercent = 100 * retained / signal;
    }
    return m;
}
