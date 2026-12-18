// SPDX-License-Identifier: GPL-3.0-only
#include "../audioanalysis.h"
#include "../visualizationbuffer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <thread>
#include <atomic>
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
    auto invalid = tone(440, 48000, 8192);
    invalid.back() = std::numeric_limits<float>::quiet_NaN();
    check(analyzer.analyze(invalid, 48000).spectrumDb.empty(), "invalid samples rejected");
    // The FFT used to validate a low pitch can extend beyond both the
    // displayed spectrum and the short window used for the pitch estimate.
    mu::fermata::AudioAnalysis shortWindow(2048);
    auto history = tone(55, 48000, 8192);
    check(shortWindow.analyze(history, 48000).fundamental > 0, "low pitch uses extended history");
    history[1024] = std::numeric_limits<float>::quiet_NaN();
    const auto damaged = shortWindow.analyze(history, 48000);
    check(damaged.spectrumDb.size() == 1025 && damaged.fundamental == 0 && damaged.confidence == 0,
          "bad history invalidates pitch without hiding the clean spectrum");
    analyzer.setSize(65536);
    check(analyzer.analyze(tone(440, 48000, 8192), 48000).spectrumDb.size() == 4097,
          "invalid FFT size leaves the previous window usable");
    for (double hz : { 55.0, 1568.0 }) {
        const auto result = analyzer.analyze(tone(hz, 48000, 16384), 48000);
        check(result.fundamental > 0 && std::abs(result.fundamental / hz - 1) < 0.01, "extended pitch range");
    }
    for (double rate : { 44100.0, 48000.0, 96000.0 }) {
        for (double hz : { 30.87, 41.20, 440.0, 1000.0, 1300.0, 2093.0, 2637.0, 3000.0, 3500.0 }) {
            const auto pitch = analyzer.analyze(tone(hz, rate, 16384), rate);
            check(pitch.confidence >= 0.92 && std::abs(1200 * std::log2(pitch.fundamental / hz)) < 2,
                  "bass through high treble within two cents");
        }
        for (double hz = 2000; hz <= 3500; hz += 13) {
            const auto pitch = analyzer.analyze(tone(hz, rate, 8192), rate);
            check(pitch.confidence >= 0.92 && std::abs(1200 * std::log2(pitch.fundamental / hz)) < 2,
                  "high-frequency sweep within two cents");
        }
    }
    auto quiet = tone(440, 48000, 16384);
    for (auto& sample : quiet) { sample *= 0.001f / 0.6f; }
    check(analyzer.analyze(quiet, 48000).fundamental > 0, "quiet pitch");
    std::vector<float> stretched(16384);
    for (size_t i = 0; i < stretched.size(); ++i) {
        for (int h = 1; h <= 8; ++h) {
            stretched[i] += float(0.4 / h * std::sin(2 * PI * 220 * h * 1.005 * i / 48000));
        }
    }
    check(analyzer.analyze(stretched, 48000).fundamental > 0, "stretched harmonics");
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

    mu::fermata::VisualizationBuffer buffer;
    std::vector<float> stereo(1024);
    for (size_t i = 0; i < stereo.size(); ++i) {
        stereo[i] = float(i) / 1024;
    }
    const auto original = stereo;
    auto first = buffer.subscribe();
    auto second = buffer.subscribe();
    buffer.push(stereo.data(), stereo.size() / 2, 2, 48000);
    mu::fermata::VisualizationBuffer::Packet packet;
    check(first->pop(packet) && packet.frames == 256 && packet.sampleRate == 48000
          && packet.left[1] == stereo[2] && packet.right[1] == stereo[3], "stereo capture");
    check(second->pop(packet) && packet.left[1] == stereo[2], "independent readers");
    check(stereo == original, "capture leaves samples unchanged");
    first.reset();
    while (second->pop(packet)) {}
    buffer.push(stereo.data(), 512, 2, 48000);
    check(second->pop(packet), "remaining reader survives unsubscribe");
    second.reset();
    {
        auto slow = buffer.subscribe();
        auto fast = buffer.subscribe();
        for (int i = 0; i < 200; ++i) {
            buffer.push(stereo.data(), 257, 1, 44100);
            check(fast->pop(packet) && packet.frames == 256 && packet.right[17] == stereo[17],
                  "a full reader does not stall mono capture");
            check(fast->pop(packet) && packet.frames == 1 && packet.left[0] == stereo[256]
                  && packet.right[0] == stereo[256], "partial packet retains mono samples");
        }
        size_t packets = 0;
        while (slow->pop(packet)) { ++packets; }
        check(packets > 0 && packets < 400, "backpressure bounds queue size");
        const auto expected = packet.firstFrame + packet.frames;
        buffer.push(stereo.data(), 1, 1, 44100);
        check(slow->pop(packet) && packet.firstFrame > expected, "loss is visible to the affected reader");
        const auto contiguous = packet.firstFrame + 1;
        slow->reset();
        buffer.formatChanged();
        buffer.push(stereo.data(), 1, 2, 44100);
        check(slow->pop(packet) && packet.firstFrame > contiguous && packet.channels == 2
              && packet.generation == 1, "seek, channel and device changes remain observable");
    }
    {
        auto reader = [&]() {
            mu::fermata::VisualizationBuffer source;
            auto subscription = source.subscribe();
            source.push(stereo.data(), 1, 2, 48000);
            return subscription;
        }();
        check(reader->pop(packet) && packet.right[0] == stereo[1], "reader can outlive audio engine");
    }
    {
        std::vector<std::unique_ptr<mu::fermata::VisualizationBuffer::Reader>> readers;
        for (int i = 0; i < 32; ++i) { readers.push_back(buffer.subscribe()); }
        check(!buffer.subscribe(), "full registry rejects subscription");
        readers.pop_back();
        check(bool(buffer.subscribe()), "released slot can be reused");
    }
    {
        auto reader = buffer.subscribe();
        std::atomic<bool> done { false };
        std::atomic<int> corrupt { 0 };
        size_t received = 0;
        std::thread producer([&]() {
            for (int i = 1; i <= 10000; ++i) {
                std::vector<float> frame(512, float(i));
                buffer.push(frame.data(), 256, 2, 48000);
            }
            done.store(true);
        });
        std::thread consumer([&]() {
            mu::fermata::VisualizationBuffer::Packet p;
            while (true) {
                if (!reader->pop(p)) {
                    if (done.load()) { break; }
                    std::this_thread::yield();
                    continue;
                }
                ++received;
                for (size_t i = 0; i < p.frames; ++i) {
                    if (p.left[i] != p.left[0] || p.right[i] != p.left[0]) { ++corrupt; break; }
                }
            }
        });
        for (int i = 0; i < 100; ++i) { auto temporary = buffer.subscribe(); }
        producer.join();
        consumer.join();
        check(received > 0 && corrupt.load() == 0, "concurrent reader packets remain intact");
    }
    for (double rate : { 48000.0, 96000.0 }) {
        analyzer.setSize(2048);
        for (double hz : { 82.41, 110.0 }) {
            const auto low = analyzer.analyze(tone(hz, rate, 8192, true), rate);
            check(low.fundamental > 0 && std::abs(low.fundamental / hz - 1) < 0.02, "low pitch");
            auto dc = tone(hz, rate, 8192, true);
            for (auto& sample : dc) { sample += 0.6f; }
            const auto biased = analyzer.analyze(dc, rate);
            check(biased.fundamental > 0 && std::abs(biased.fundamental / hz - 1) < 0.02, "low pitch with DC bias");
        }
        std::vector<float> missing(8192), alias(8192);
        for (size_t i = 0; i < missing.size(); ++i) {
            const double phase = 2 * PI * 110 * i / rate;
            for (int h = 2; h <= 6; ++h) { missing[i] += float(0.15 * std::sin(h * phase)); }
            alias[i] = float(0.8 * std::sin(2 * PI * 10000 * i / rate));
        }
        const auto absent = analyzer.analyze(missing, rate);
        check(absent.fundamental > 0 && std::abs(absent.fundamental / 110 - 1) < 0.02, "missing fundamental");
        check(analyzer.analyze(alias, rate).fundamental == 0, "high frequency does not alias to a pitch");
    }
    if (argc > 1 && std::string(argv[1]) == "--benchmark") {
        analyzer.setSize(8192);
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
