# Verification

The isolated C++ test exercises FFT bin accuracy and pitch estimation at
44.1, 48 and 96 kHz for A2, A3, C4, E4, A4 and A5. It also checks a stronger
second harmonic, silence at each FFT size, deterministic noise, a C major
chord, stereo transfer and preservation of the source samples. Damaged
samples in the extended pitch window suppress the pitch estimate while
leaving a valid, shorter display spectrum visible. The lab suite checks
that non-finite harmonics, peak inputs and bin energies are rejected.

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

## Desktop regression checks

When MuseScore unit tests are enabled, the normal CTest run includes the
core suites. With Muse audio tests enabled, it also includes a native mixer
test. On Windows, CTest adds the configured Qt and bundled dependency
directories to the mixer test's PATH. This lets the mixer test run before
installation. For the desktop smoke test, use a deployed application or
put its Qt and codec DLLs on PATH. Supply the Qt platform plugin directory
if the offscreen plugin is missing from the installation.

```powershell
cmake --build R:/msvc.build/short --config RelWithDebInfo --parallel 2 `
    --target fermata_analysis_tests fermata_lab_tests fermata_audio_tests
ctest --test-dir R:/msvc.build/short -C RelWithDebInfo -R '^fermata_' --output-on-failure
python src/fermata/tests/offscreen_smoke.py R:/msvc.build/short/rc-install/bin/MuseScoreFermata5.exe `
    --platform-plugin-dir "$env:QT_DIR/plugins/platforms" --check-export
```

The smoke test uses a temporary profile and disabled audio output. It checks
startup, verifies that both exported formats retain the test note and
exports a 176-note score containing a repeated phrase and varied melody.
Pass `--ruby <path-to-ruby>` to execute that generated fixture with
`src/fermata/tests/sonicpi_trace.rb` and verify every onset and pitch.
The recorder executes Ruby code. Use it only with trusted test exports.
The native test checks mixer registration, channel and sample-rate changes,
shutdown and restart. Neither test drives a physical audio device.

An earlier December 2026 compression check compared exports of all 11 repository
demos using the Sonic Pi 4.6 pre-parser, bundled Ruby 3.4.4 and the silent
event recorder. All 37,955 note and sample events matched by track, order,
onset, synth or sample, pitch, sustain and amplitude. Combined script size
fell from 2,980,536 to 470,807 bytes. The largest export, `goldberg.mscz`,
still needed file playback. Sonic Pi's `run_file` method loaded its 34,178
events into the recorder. Live sound and interactive clipboard behavior
still need manual checks. See the [release log](release-log.md) for the
latest demo export and playback trace counts.

## Earlier Windows verification

The RelWithDebInfo MuseScoreStudio target and installation were built with
Visual Studio 2026 Build Tools. The executable's version check returned
MuseScoreStudio5Development 5.0.0. A headless export of demos/Fugue_1.mscx
produced four PNG pages.

The original benchmark reused a 2048-sample analysis window from an earlier
test. The benchmark now sets the window to 8192 samples before timing 100
iterations at 48 kHz. This measures the analysis routine alone, including FFT
and pitch estimation. It excludes rendering, audio latency and other application
CPU usage.

Run the benchmark after building the standalone tests.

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

## Release regression checks

The standalone tests cover 30.87 Hz and 41.2 Hz bass notes and a 2–3.5 kHz
sweep with a two-cent tolerance at 44.1, 48 and 96 kHz. Capture checks cover
overflow, discontinuities, independent readers and concurrent subscription.
The project tests exercise autosave provenance, explicit save requests and
a failed Ruby export to a real temporary file. The desktop smoke check
also exercises creation, failed replacement and successful replacement.

Run CTest with the same drive letter used at configuration time. On Windows
prepend the deployed bin folder and the build's _deps/libsndfile/bin to
PATH for the upstream suites. Set QT_QPA_PLATFORM to offscreen and
QT_QPA_PLATFORM_PLUGIN_PATH to your Qt kit's plugins/platforms directory.
Set QT_PLUGIN_PATH to its plugins directory. For a deployed smoke check,
clear the plugin path overrides and remove the Qt
SDK from PATH so missing runtime dependencies are visible.

~~~powershell
python src/fermata/tests/offscreen_smoke.py msvc.build/short/rc-install/bin/MuseScoreFermata5.exe --check-export --ruby "C:/Program Files/Sonic Pi/app/server/native/ruby/bin/ruby.exe"
~~~

Ruby replay checks event ordering and time. Use Sonic Pi itself to listen
for sample balance and synthesis differences.

Use --standard to exercise the notation workspace with Fermata disabled.
Use --legacy-score with a known 4.x MSCZ to check that an untouched copy
stays clean when the autosave timer fires. That check takes about a minute.

## Windows installation files

On Python 3.11 or newer, verify the published checksums, extract the setup
EXE and MSI without installing them, and compare the payloads with the deployed
application by relative path and SHA-256. The script checks executable
registration and the desktop and Start menu shortcut targets. It also detects
global file or protocol registration, the upstream update task and accidental
distribution of MNX development files.

~~~powershell
python src/fermata/tests/verify_windows_package.py msvc.build/release msvc.build/short/rc-install msvc.build/rc-wix/dark.exe
~~~
