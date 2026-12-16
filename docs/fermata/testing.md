# Verification

The isolated C++ test exercises FFT bin accuracy and pitch estimation at
44.1, 48 and 96 kHz for A2, A3, C4, E4, A4 and A5. It also checks a stronger
second harmonic, silence at each FFT size, deterministic noise, a C major
chord, stereo transfer and preservation of the source samples.

The test does not establish end-to-end playback synchronization or device
latency. Measure those with a score and an audio output device.

## Manual acceptance checklist

- Open a native score and a MIDI import. Toggle Fermata View and verify the
  previous score display mode returns.
- Play a note, scales, chords, sustained notes, arpeggios and a two-staff
  piano score. Check the strike line and key illumination.
- Exercise tempo changes, repeats, transposing instruments, instrument
  changes, pause, seek and looping.
- Select individual instruments and staves in a multi-instrument score.
- Check waveform channel selection, triggering, gain, time windows and
  spectrum FFT sizes, ranges, scales and pitch markers.
- Resize at 1366×768, 1920×1080, 2560×1440 and 3840×2160. Check display
  scaling, multiple monitors, split persistence and reset.
- Switch scores and close the application during playback. Verify editing,
  undo and redo, audio quality, CPU and memory usage.

## Windows verification

The RelWithDebInfo MuseScoreStudio target and installation were built with
Visual Studio 2026 Build Tools. The executable's version check returned
MuseScoreStudio5Development 5.0.0. A headless export of demos/Fugue_1.mscx
produced four PNG pages.

The standalone Release CTest run passed 1/1 tests. On this machine the optional
8192-sample analysis benchmark averaged 0.43 ms per frame over 100 iterations
at 48 kHz. This measures the analysis routine alone, including FFT and pitch
estimation. It does not measure rendering, audio latency or total application
CPU usage.

Run the benchmark with:

```powershell
& '.\msvc.build\fermata-analysis-tests\Release\fermata_analysis_tests.exe' --benchmark
```

## Desktop smoke check

The installed Windows build opened a MIDI score in Fermata View. During
playback the score cursor, falling notes, highlighted keys, waveform and
spectrum were visible. The screenshot below has an unrelated video overlay
redacted.

![Fermata View during MIDI playback](workspace.png)

This check did not establish device latency, sustained frame rate, audio
glitch rates or full acceptance coverage. The manual checklist above remains
open for detailed testing.
