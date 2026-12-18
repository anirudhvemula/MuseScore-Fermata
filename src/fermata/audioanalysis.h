// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

namespace mu::fermata {
// Analysis runs on a worker thread. All frequencies are derived from the supplied sample rate.
struct Analysis {
    std::vector<float> spectrumDb;
    double fundamental = 0.0;
    double confidence = 0.0;
};

class AudioAnalysis
{
public:
    explicit AudioAnalysis(size_t size = 8192) { setSize(size); }
    void setSize(size_t size);
    Analysis analyze(const std::vector<float>& samples, double sampleRate);

private:
    size_t m_size = 0;
    std::vector<float> m_window;
    std::vector<std::complex<float> > m_fft;
    std::vector<double> m_difference;
    std::vector<double> m_filtered;
    std::vector<double> m_kernel;
    std::vector<float> m_validationWindow;
    std::vector<std::complex<float>> m_validation;
    double m_windowSum = 0.0;
};
}
