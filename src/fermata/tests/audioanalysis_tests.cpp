// SPDX-License-Identifier: GPL-3.0-only
#include "../audioanalysis.h"
#include "../../../muse/framework/audio/common/visualizationbuffer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <random>
#include <string>
#include <vector>

static constexpr double PI = 3.14159265358979323846;
static int failures = 0;

static void check(bool condition, const char* description)
{
    if (!condition) {
        std::cerr << "FAIL " << description << '\n';
        ++failures;
    }
}

static std::vector<float> tone(double frequency, double rate, size_t count, bool harmonic = false)
{
    std::vector<float> samples(count);
    for (size_t i = 0; i < count; ++i) {
        const double phase = 2 * PI * frequency * i / rate;
        samples[i] = float(0.6 * std::sin(phase) + (harmonic ? 0.9 * std::sin(2 * phase) : 0));
    }
    return samples;
}

int main(int argc, char** argv)
{
    mu::fermata::AudioAnalysis analyzer;
    for (double rate : { 44100.0, 48000.0, 96000.0 }) {
        for (double hz : { 110.0, 220.0, 261.63, 329.63, 440.0, 880.0 }) {
            for (bool harmonic : { false, true }) {
                const auto result = analyzer.analyze(tone(hz, rate, 8198, harmonic), rate);
                check(result.fundamental > 0 && std::abs(result.fundamental / hz - 1) < 0.01,
                      "pitch within one percent");
                const size_t peak = std::max_element(result.spectrumDb.begin(), result.spectrumDb.end())
                                    - result.spectrumDb.begin();
                const double expected = harmonic ? 2 * hz : hz;
                check(std::abs(double(peak) * rate / 8192 - expected) <= rate / 8192,
                      "FFT peak within one bin");
            }
        }
    }
    for (size_t size : { 2048, 4096, 8192, 16384 }) {
        analyzer.setSize(size);
        const auto silence = analyzer.analyze(std::vector<float>(size), 48000);
        check(silence.fundamental == 0, "silence has no pitch");
        check(silence.spectrumDb.size() == size / 2 + 1, "FFT size");
    }
    analyzer.setSize(8192);
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> noise(-1, 1);
    std::vector<float> samples(8192);
    for (auto& sample : samples) {
        sample = noise(rng);
    }
    check(analyzer.analyze(samples, 48000).fundamental == 0, "noise has no pitch");
    auto chord = tone(261.63, 48000, 8192);
    const auto third = tone(329.63, 48000, 8192);
    const auto fifth = tone(392.0, 48000, 8192);
    for (size_t i = 0; i < chord.size(); ++i) {
        chord[i] = (chord[i] + third[i] + fifth[i]) / 3;
    }
    check(analyzer.analyze(chord, 48000).fundamental == 0, "chord has no single pitch");

    muse::audio::VisualizationBuffer buffer;
    std::vector<float> stereo(1024);
    for (size_t i = 0; i < stereo.size(); ++i) {
        stereo[i] = float(i) / 1024;
    }
    const auto original = stereo;
    buffer.setEnabled(true);
    buffer.push(stereo.data(), stereo.size() / 2, 2, 48000);
    muse::audio::VisualizationBuffer::Packet packet;
    check(buffer.pop(packet) && packet.frames == 256 && packet.sampleRate == 48000
          && packet.left[1] == stereo[2] && packet.right[1] == stereo[3], "stereo capture");
    check(stereo == original, "capture leaves samples unchanged");
    while (buffer.pop(packet)) {
    }
    buffer.setEnabled(false);
    buffer.push(stereo.data(), 512, 2, 48000);
    check(!buffer.pop(packet), "disabled capture");
    if (argc > 1 && std::string(argv[1]) == "--benchmark") {
        const auto input = tone(329.63, 48000, 8192, true);
        const auto start = std::chrono::steady_clock::now();
        constexpr int iterations = 100;
        for (int i = 0; i < iterations; ++i) {
            analyzer.analyze(input, 48000);
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::cout << "8192-sample analysis: " << ms / iterations << " ms/frame\n";
    }
    return failures ? 1 : 0;
}
