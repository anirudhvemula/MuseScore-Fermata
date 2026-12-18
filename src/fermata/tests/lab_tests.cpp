// SPDX-License-Identifier: GPL-3.0-only
#include "../fourierstudio.h"
#include "../instrumentlab.h"
#include "../sonicpigenerator.h"
#include "../codelinetimeline.h"
#include "../sonicpitrackfilter.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <set>

using namespace mu::fermata;
static int failures = 0;
static void check(bool value, const char* label)
{
    if (!value) { std::cerr << "FAIL " << label << '\n'; ++failures; }
}

int main()
{
    constexpr double pi = 3.14159265358979323846;
    CodeLineTimeline timeline;
    timeline.add(0, 0, 5, 10);
    timeline.add(1, 2, 12, 20);
    timeline.add(1, 6, 7, 21);
    check(timeline.active(4) == std::vector<int>({20, 10}), "latest active onset first");
    check(timeline.active(6.5) == std::vector<int>({21, 20}), "expired track and overlapping notes");
    check(timeline.active(8) == std::vector<int>({20}) && timeline.active(12).empty(), "rest clears highlights");
    const std::set<std::pair<int, int>> masterTracks { {1, 0}, {2, 0}, {2, 1}, {3, 0} };
    const auto excerpt = selectSonicPiTracks(masterTracks, [](const auto& id) { return id.first == 2; });
    check(excerpt == std::vector<std::pair<int, int>>({ {2, 0}, {2, 1} }), "excerpt includes only its parts");
    for (double hz : { 220.0, 440.0 }) {
        auto wave = FourierStudio::synthesize(FourierStudio::preset(FourierStudio::Preset::Sine, 32), hz, 48000, 1024);
        check(wave.size() == 1024 && std::abs(wave[17] - std::sin(2 * pi * hz * 17 / 48000)) < 1e-6, "sine");
    }
    auto square = FourierStudio::preset(FourierStudio::Preset::Square, 32);
    auto saw = FourierStudio::preset(FourierStudio::Preset::Saw, 32);
    auto triangle = FourierStudio::preset(FourierStudio::Preset::Triangle, 32);
    check(square[1].amplitude == 0 && std::abs(square[2].amplitude - 4 / (3 * pi)) < 1e-12, "square");
    check(saw[1].phase == pi && saw[1].amplitude > 0, "saw");
    check(triangle[1].amplitude == 0 && triangle[2].phase == pi, "triangle");
    square[0].enabled = false;
    check(FourierStudio::synthesize(square, 12000, 48000, 8) == std::vector<float>(8), "Nyquist and mute");
    check(FourierStudio::synthesize(square, 24000, 48000, 8).empty(), "invalid fundamental");
    std::vector<float> quadrature(8192), nyquist(8192);
    for (size_t i = 0; i < quadrature.size(); ++i) {
        quadrature[i] = float(0.7 * std::sin(2 * pi * 443.3 * i / 48000 - 2.4));
        nyquist[i] = i % 2 ? -0.5f : 0.5f;
    }
    const auto extracted = FourierStudio::extractHarmonics(quadrature, 443.3, 48000, 1);
    check(extracted.size() == 1 && std::abs(extracted[0].amplitude - 0.7) < 0.001
          && std::abs(extracted[0].phase + 2.4) < 0.001, "off-bin phase and amplitude");
    auto biased = quadrature;
    for (auto& sample : biased) { sample += 0.8f; }
    const auto dcFree = FourierStudio::extractHarmonics(biased, 443.3, 48000, 1);
    check(dcFree.size() == 1 && std::abs(dcFree[0].amplitude - extracted[0].amplitude) < 1e-5, "harmonic DC rejection");
    const auto edge = FourierStudio::extractHarmonics(nyquist, 12000, 48000, 2);
    const auto edgeWave = FourierStudio::synthesize(edge, 12000, 48000, 8);
    check(edge.size() == 2 && std::abs(edge[1].amplitude - 0.5) < 0.001
          && edgeWave.size() == 8 && std::abs(edgeWave[0] - 0.5) < 0.001, "Nyquist harmonic");
    std::vector<std::complex<double>> input(8192);
    std::mt19937 rng(42);
    std::uniform_real_distribution<double> random(-0.8, 0.8);
    std::vector<float> original(input.size());
    for (size_t i = 0; i < input.size(); ++i) { input[i] = random(rng); original[i] = float(input[i].real()); }
    const auto start = std::chrono::steady_clock::now();
    const auto fft = FourierStudio::transform(input, false);
    const auto reconstructed = FourierStudio::reconstruct(fft, std::vector<bool>(4097, true));
    const auto elapsed = std::chrono::steady_clock::now() - start;
    const auto metrics = FourierStudio::compare(original, reconstructed);
    check(metrics.rmse < 1e-6 && std::abs(metrics.retainedEnergyPercent - 100) < 1e-4, "full FFT round trip");
    check(!FourierStudio::compare(std::vector<float>(8), std::vector<float>(8)).hasSignal, "silent metrics");
    check(FourierStudio::transform(std::vector<std::complex<double>>(3), false).empty(), "invalid FFT size");
    std::vector<std::complex<double>> tones(1024);
    for (size_t i = 0; i < tones.size(); ++i) {
        tones[i] = 0.7 * std::sin(2 * pi * 16 * i / 1024) + 0.2 * std::sin(2 * pi * 48 * i / 1024);
    }
    const auto toneFft = FourierStudio::transform(tones, false);
    const auto peaks = FourierStudio::spectralPeaks(toneFft, 48000, 4);
    check(peaks.size() >= 2 && std::abs(peaks[0].frequency - 750) < 1
          && std::abs(peaks[1].frequency - 2250) < 1, "separate spectral peaks");
    const auto kept = FourierStudio::strongestBins(toneFft, 1);
    check(kept.size() == 513 && kept[16] && !kept[48], "strongest bin selection");
    std::vector<std::complex<double>> withDc(8);
    withDc[0] = 4;
    withDc[1] = withDc[7] = 3;
    const auto dominant = FourierStudio::strongestBins(withDc, 1);
    check(dominant[1] && !dominant[0], "conjugate pair carries more energy than DC");
    withDc[4] = 5;
    check(FourierStudio::strongestBins(withDc, 1)[4], "Nyquist and DC have equal weighting");
    auto invalidBins = withDc;
    invalidBins[2] = { 0.0, std::numeric_limits<double>::quiet_NaN() };
    check(FourierStudio::strongestBins(invalidBins, 1).empty(), "reject non-finite bin energies");
    check(FourierStudio::spectralPeaks(invalidBins, 48000, 4).empty(), "reject non-finite peaks");
    auto invalidSamples = quadrature;
    invalidSamples[5] = std::numeric_limits<float>::infinity();
    check(FourierStudio::extractHarmonics(invalidSamples, 440, 48000, 2).empty(), "reject non-finite harmonics");
    const auto bins32 = FourierStudio::strongestBins(toneFft, 32);
    check(std::count(bins32.begin(), bins32.end(), true) == 32, "bin count includes DC");
    const auto reduced = FourierStudio::reconstruct(toneFft, kept);
    check(reduced.size() == tones.size() && std::abs(reduced[8] - tones[8].real()) > 0.1,
          "partial reconstruction differs from original");
    check(FourierStudio::spectralPeaks(std::vector<std::complex<double>>(1024), 48000, 16).empty(), "silent peaks");
    std::cout << "8192 frame FFT and reconstruction: " << std::chrono::duration<double, std::milli>(
        elapsed).count() << " ms\n";
    check(std::abs(InstrumentLab::fretDistance(1, 12) - 0.5) < 1e-12, "twelfth fret");
    check(InstrumentLab::tuning(Instrument::Violin) == std::vector<int>({55,62,69,76}), "violin tuning");
    check(InstrumentLab::tuning(Instrument::Cello) == std::vector<int>({36,43,50,57}), "cello tuning");
    check(InstrumentLab::tuning(Instrument::Bass, 6).size() == 6, "six string bass");
    check(InstrumentLab::trumpet(58).valves == 0 && InstrumentLab::trumpet(58).partial == 2, "Bb trumpet written C4");
    check(InstrumentLab::trumpet(59).valves == 7 && InstrumentLab::trumpet(59).partial == 3, "Bb trumpet written C#4");
    check(InstrumentLab::trumpet(20).valves == -1, "trumpet range");
    check(InstrumentLab::fluteKeys(60) == 1263, "flute low C keys");
    check(InstrumentLab::fluteKeys(74) == (1|4|8|32|64|128), "flute middle D keys");
    check(InstrumentLab::fluteKeys(96) == -1, "flute range");
    auto chord = InstrumentLab::resolve(Instrument::Guitar, {40,47,52,56,59,64}, 22);
    unsigned used = 0;
    for (const auto& p : chord) { if (p.stringIndex >= 0) { used |= 1u << p.stringIndex; } }
    check(used == 63, "guitar chord uses distinct strings");
    auto impossible = InstrumentLab::resolve(Instrument::Guitar, {20}, 22);
    check(impossible[0].stringIndex == -1, "out of range");
    for (const auto& pitches : std::vector<std::vector<int>> { {55,69,62}, {76,55,69,62} }) {
        const auto positions = InstrumentLab::resolve(Instrument::Violin, pitches, 22);
        unsigned strings = 0;
        for (const auto& p : positions) { if (p.stringIndex >= 0) { strings |= 1u << p.stringIndex; } }
        check(strings == (pitches.size() == 3 ? 7u : 15u), "bowed adjacency independent of order");
    }
    const auto separated = InstrumentLab::resolve(Instrument::Violin, {55,69}, 0);
    check(separated[0].stringIndex < 0 || separated[1].stringIndex < 0, "bowed strings cannot skip a string");
    check(InstrumentLab::trumpet(60, 0).valves == 0 && InstrumentLab::trumpet(58, 2).valves == 0, "transposing trumpet");
    const auto partial = InstrumentLab::resolve(Instrument::Guitar, {40,45,50,55,59,64,76}, 22);
    size_t resolved = 0;
    for (const auto& p : partial) { if (p.stringIndex >= 0) { ++resolved; } }
    check(resolved == 6, "partial chord resolution");
    for (const auto instrument : { Instrument::Guitar, Instrument::Violin }) {
        std::vector<int> dense;
        for (int pitch = 48; pitch < 89; ++pitch) { dense.push_back(pitch); }
        const auto before = std::chrono::steady_clock::now();
        const auto positions = InstrumentLab::resolve(instrument, dense, 22);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - before).count();
        check(positions.size() == dense.size() && ms < 2000, "dense chord resolves within budget");
        std::cout << "Dense chord resolution: " << ms << " ms\n";
    }
    auto script = SonicPiGenerator::generate({ {0,60,0,500000,0.7,"piano"}, {0,64,0,500000,0.7,"piano"},
        {1,67,250000,250000,0.7,"sine"} }, "Title\nsystem 'bad'");
    check(script.code.find("\nsystem") == std::string::npos, "safe metadata");
    const auto title = SonicPiGenerator::generate({ {0,60,0,500000,0.7,"piano"} }, "ring = 1\r\nscale=2");
    check(title.code.find("ring =") == std::string::npos && title.code.find("scale=") == std::string::npos
          && title.code.find('\r') == std::string::npos, "title cannot trigger Sonic Pi assignment checks");
    check(script.code.find("sleep 0.25\n") != std::string::npos && script.eventLines.size() == 3, "timing and source map");
    check(SonicPiGenerator::safeSynth("bad; system") == "piano", "safe synth");
    const auto unmapped = SonicPiGenerator::generate({ {0,58,0,500000,0.7,"piano",true} }, "");
    check(unmapped.code.empty() && unmapped.eventLines.empty(), "unmapped percussion alone cannot produce a script");
    const auto mixed = SonicPiGenerator::generate({ {0,58,0,500000,0.7,"piano",true}, {0,38,500000,500000,0.7,"piano",true} }, "");
    check(mixed.code.find("sleep 0.5\n") != std::string::npos && mixed.code.find("sample :drum_snare_hard") != std::string::npos
          && mixed.eventLines.size() == 1 && mixed.eventLines.front().source == 1,
          "omitted events preserve timing and original source indices");
    std::vector<SonicPiNote> repeated;
    for (int i = 0; i < 256; ++i) {
        const int64_t onset = 100001 + i * 500000;
        repeated.push_back({ 0, 60, onset, 250000, 0.7, "piano" });
        repeated.push_back({ 0, 64, onset, 125000, 0.6, "piano" });
        repeated.push_back({ 0, 38, onset + 250000, 100000, 0.5, "piano", true });
    }
    const auto loops = SonicPiGenerator::generate(repeated, "");
    check(loops.code.find("256.times do") != std::string::npos && loops.code.size() < 600
          && loops.code.find("sleep 0.100001") != std::string::npos, "exact finite loop with separate lead-in");
    check(loops.eventLines.size() == repeated.size(), "every repeat maps to the score");
    const auto fileLoops = SonicPiGenerator::generate(repeated, "", SonicPiGenerator::LineMap::Omit);
    check(fileLoops.eventLines.empty() && fileLoops.code == loops.code, "file loops need no playback index");
    for (size_t i = 0; i < loops.eventLines.size(); ++i) {
        const auto& event = loops.eventLines[i];
        check(event.source == i && event.line == loops.eventLines[i % 3].line, "loop line reused on every pass");
    }
    repeated[4].durationUs += 1;
    repeated[7].amplitude = 0.4;
    repeated[10].synth = "blade";
    repeated[14].startUs += 1;
    const auto varied = SonicPiGenerator::generate(repeated, "");
    check(varied.code.find("256.times do") == std::string::npos && varied.code.find("0.125001") != std::string::npos
          && varied.code.find(":blade") != std::string::npos && varied.code.find("0.250001") != std::string::npos,
          "duration, voice, dynamics and microsecond timing differences survive");
    std::vector<SonicPiNote> melody;
    for (int i = 0; i < 200; ++i) {
        melody.push_back({ 0, double(40 + (i * 17 + i / 7) % 47), i * 125000, 110000, 0.5, "piano" });
    }
    std::reverse(melody.begin(), melody.end());
    const auto packed = SonicPiGenerator::generate(melody, "Compact");
    const auto filePacked = SonicPiGenerator::generate(melody, "Compact", SonicPiGenerator::LineMap::Omit);
    check(filePacked.eventLines.empty() && filePacked.code == packed.code, "compact file matches displayed code");
    check(packed.code.find("seq[") != std::string::npos && packed.code.size() < 2700, "compact varying melody");
    check(packed.eventLines.size() == melody.size(), "all compact notes retained");
    const auto lineCount = std::count(packed.code.begin(), packed.code.end(), '\n');
    for (size_t i = 0; i < packed.eventLines.size(); ++i) {
        const auto& event = packed.eventLines[i];
        check(event.source == melody.size() - 1 - i && event.line >= 0 && event.line < lineCount,
              "compact lines mapped to original note order");
    }
    check(!SonicPiGenerator::percussionSample(56).empty(), "cowbell mapping");
    check(SonicPiGenerator::percussionSample(60) == "drum_tom_hi_hard", "bongo uses a bundled sample");
    const auto micro = SonicPiGenerator::generate({ { 0, 60.5, 0, 500000 } }, "");
    check(micro.code.find("play 60.5,") != std::string::npos, "fractional MIDI pitch survives");
    std::vector<Harmonic> eight(8, { 1.0, 0.0, true });
    const auto scaled = SonicPiGenerator::harmonicScript(eight, 2000, 0.5, 48000);
    check(scaled.find("amp: 0.08333333") != std::string::npos && scaled.find("H7") == std::string::npos,
          "only emitted harmonics contribute to gain");
    const auto high = SonicPiGenerator::harmonicScript(FourierStudio::preset(FourierStudio::Preset::Square, 8),
                                                        13000, 0.5, 96000);
    check(high.empty(), "a script without playable harmonics is not exported");
    check(SonicPiGenerator::harmonicScript({ { 1.0, 0.0, false } }, 440, 1, 48000).empty(),
          "disabled harmonics cannot produce an empty export");
    return failures ? 1 : 0;
}
