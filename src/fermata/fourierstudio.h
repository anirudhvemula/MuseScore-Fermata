// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <complex>
#include <cstddef>
#include <vector>

namespace mu::fermata {
struct Harmonic {
    double amplitude = 0.0;
    double phase = 0.0; // radians, sine convention
    bool enabled = true;
};

struct ReconstructionMetrics {
    double rmse = 0.0;
    double normalizedRmse = 0.0;
    double signalToErrorDb = 0.0;
    double retainedEnergyPercent = 0.0;
    bool hasSignal = false;
};

struct SpectralPeak {
    double frequency = 0.0;
    double amplitude = 0.0;
};

class FourierStudio
{
public:
    static constexpr size_t MAX_HARMONICS = 128;
    enum class Preset { Sine, Square, Saw, Triangle };
    static std::vector<Harmonic> preset(Preset type, size_t count);
    static std::vector<float> synthesize(const std::vector<Harmonic>& harmonics, double fundamental,
                                         double sampleRate, size_t frames, double startPhase = 0.0,
                                         double dc = 0.0);
    static std::vector<Harmonic> extractHarmonics(const std::vector<float>& samples, double fundamental,
                                                  double sampleRate, size_t count);
    // Forward and inverse transforms use an unwindowed radix-2 frame.
    static std::vector<std::complex<double>> transform(std::vector<std::complex<double>> input, bool inverse);
    static std::vector<float> reconstruct(const std::vector<std::complex<double>>& coefficients,
                                          const std::vector<bool>& keepPositiveBins);
    static std::vector<bool> strongestBins(const std::vector<std::complex<double>>& coefficients, size_t count);
    static std::vector<SpectralPeak> spectralPeaks(const std::vector<std::complex<double>>& coefficients,
                                                   double sampleRate, size_t count);
    static ReconstructionMetrics compare(const std::vector<float>& original, const std::vector<float>& reconstruction);
};
}
