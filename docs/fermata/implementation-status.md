# v0.4 implementation status

> Historical snapshot. See the [current release log](release-log.md) for later changes and tests.


The starting revision `34ce01242e` contained a native piano roll, waveform and
spectrum displays, a capture buffer and background pitch analysis. The new
work uses those playback and capture interfaces. No native score format changes
are required.

## Verification

The standalone MSVC Release tests cover pitch analysis, capture isolation,
mathematical presets, Nyquist filtering, a full-coefficient 8192-sample FFT
round trip with RMSE below 1e-6, silence, string tunings and feasibility, and
safe Ruby generation and timing. Run them with the commands in `build.md`,
using `msvc.build/fermata-lab-tests` as the build directory. The test executable
prints a transform timing for the current machine.

The Windows `MuseScoreStudio` RelWithDebInfo target built successfully with
Visual Studio 18 2026 and Qt 6.11.2. Its install step placed the executable at
`msvc.build/short/install/bin/MuseScoreFermata5.exe`. Both CTest suites passed.
One Release run measured 0.46 ms for an 8192-sample FFT and reconstruction.
This is a single local measurement, not a real-time guarantee.

## Build and launch

Follow [the Windows build guide](build.md) for the application and its Qt and
Visual Studio prerequisites. To run the additional tests from the repository
root, use the Visual Studio CMake installation or a CMake on PATH.

```powershell
cmake -S src/fermata/tests -B msvc.build/fermata-lab-tests -G 'Visual Studio 18 2026' -A x64
cmake --build msvc.build/fermata-lab-tests --config Release
ctest --test-dir msvc.build/fermata-lab-tests -C Release --output-on-failure
& '.\msvc.build\short\install\bin\MuseScoreFermata5.exe'
```

The Windows startup was verified through the main MuseScore Studio window and
welcome dialog after replacing the unavailable QtQuick.Dialogs import with the
existing Muse.Interactive file dialog. Feature interaction still needs testing.

## Remaining work

The workspace provides partial instrument and Fourier controls, including a
B♭ trumpet chart, a two-octave Boehm flute chart and a General MIDI drum kit.
Authoritative tablature, alternate tuning,
continuous audio synthesis and comparison, richer harmonic editing and
animation, and full export options and score navigation remain open. Sonic Pi
runtime execution, interactive UI testing, screenshots, installer packaging and
large-score performance measurements require further verification.
