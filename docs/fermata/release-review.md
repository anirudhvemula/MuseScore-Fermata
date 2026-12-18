# Fermata release review

> Historical snapshot. See the [current release log](release-log.md) for later changes and tests.


Reviewed on 2026-12-17 against MuseScore `cd76be8e8a`. The review covered
the Fermata commit, local source changes and additions, the audio submodule,
and the GitHub checkout path. It was a focused review of the fork.

## Findings and changes

| Priority | Finding | Resolution |
| --- | --- | --- |
| Release blocker | A recursive clone depended on a local framework commit absent from the configured upstream branch. Additional capture fixes existed only in the submodule working tree. | Use the public framework pin and register the capture engine from the desktop app. The library, adapter and tests now live under `src/fermata`. |
| High | A reader could depend on an audio registry with a different lifetime. | Share registry ownership, keep queues independent and skip a busy registry on the audio thread. Test teardown with a surviving reader, backpressure and concurrent subscription changes. |
| High | Stored settings bypassed integer validation. Unsupported FFT sizes could reach worker allocation and indexing even when the analyzer rejected the size. | Validate persisted values against the same choices as the UI. Check device sample rates and replace non-finite input on the worker. |
| Correctness | A non-finite sample outside the displayed FFT window could silently bypass pitch validation. Non-finite Fourier coefficients could also invalidate the ordering used for peak and bin selection. | Reject corrupted pitch history while retaining the clean display spectrum. Validate the input to harmonic extraction and spectral sorting. |
| Windows tests | On a fresh build, the native mixer test exited with `0xc0000135` because the codec DLLs were missing from its search path. | Set the CTest environment for that test using Qt and the same dependency manifest used to install MuseScore. |
| Correctness | A real FFT has a single DC coefficient. Counting it twice could displace a stronger conjugate pair. | Use unit weight for DC and Nyquist and double weight for interior bins. Share the radix-2 implementation and invert the filtered frame in place. |
| Correctness | Exports could report success with no playable notes, or use previous harmonic settings while displaying an FFT reconstruction. | Reject empty scripts. Limit presets and harmonic script export to the harmonic editor. Keep WAV export available for filtered frames. |
| Performance | The workspace generated scripts on every score change, queried settings for each visible note and maintained an unused per-line timestamp vector. | Build code only when shown, read the look-ahead once per frame and keep just the track map and active-line timeline. Share track selection and pitch conversion with the writer. |
| Test accuracy | The 8192-sample benchmark reused a 2048-sample window. The reconstruction timer included unrelated assertions and transforms. | Set the FFT size before timing and stop the reconstruction timer immediately after the round trip. Register both core suites with MuseScore's CTest build. |

## Files changed during this review

The branch also contains work that predates the review. The changes made
during the review are grouped here so they can be checked separately.

- Build and registration changes cover `.gitignore`, `version.cmake`, the
  `muse` submodule reference, `src/app/{CMakeLists.txt,appfactory.cpp,main.cpp}`
  and the AppShell CMake files.
- In `src/fermata`, the changes cover `CMakeLists.txt`, `audiocapture.h`,
  `fermataaudiomodule.{cpp,h}`, `visualizationbuffer.{cpp,h}`,
  `audioanalysis.{cpp,h}`, `fft.h`, `fourierstudio.cpp`, `sonicpiscore.h`
  and `sonicpigenerator.cpp`. The export writer is in
  `src/importexport/midi/internal/sonicpiwriter.cpp`.
- In `src/appshell/qml/MuseScore/AppShell`, the changes cover
  `fermataviewmodel.{cpp,h}`, `fouriermodel.{cpp,h}` and the
  `NotationPage` files `NotationPage.qml`, `SonicPiCode.qml` and
  `FourierStudio.qml`.
- In `src/fermata/tests`, the changes cover `CMakeLists.txt`,
  `desktop_audio_tests.cpp`, `audioanalysis_tests.cpp`, `lab_tests.cpp`
  and `offscreen_smoke.py`.
- The [source map](files.md), [architecture](architecture.md),
  [build instructions](build.md), [test instructions](testing.md),
  [implementation status](implementation-status.md), [Fourier Studio](fourier-studio.md),
  [Sonic Pi export](sonic-pi-export.md) and earlier review notes
  ([fixes](review-fixes.md) and [resolution](review-resolution.md)) reflect
  the updated implementation.

## Checkout and upgrade checks

For this baseline, `git ls-files --stage muse` should show mode `160000` and
`ee692778bc8b227a78d53f1ef47e7a00046769de`. A previous local audio branch
may still be checked out under `muse`. In that situation, stage the parent
files selectively. A blanket `git add -A` or `git commit -a` can replace the
public reference with the local one. Check the staged pin before committing.
Keep downloaded installers and generated review bundles out of the release.

The local upstream changes through `5b7cc30914` passed `git apply --check`.
In a separate snapshot, the same source changes and those for the paired
framework `6a5759a640` and dependency recipes `f6be39bb04` applied cleanly.
MSVC compiled all 34 changed or added C++ source and test files individually
against those sources. This check used the existing build's generated
headers and installed dependencies, including its docking library. A full
configure, link and runtime test of the newer revision remains open.
For future upgrades, use the public framework commit paired with the new
MuseScore revision and retest the [desktop adapter](architecture.md#audio).

## Verification

- Windows x64, Visual Studio 2026 and Qt 6.11.2. The existing RelWithDebInfo
  desktop configuration built and installed `MuseScoreFermata5.exe` with
  the existing local framework checkout.
- A second CMake build used a local source snapshot with the public
  framework `ee692778bc`, dependencies `944995df0a` and developer docs
  `7d9264e685` exported from Git. All three Fermata suites and the Muse
  audio suite passed there. The mixer test also passed with only Windows
  system directories on the initial PATH.
- A second desktop executable linked the five freshly built Muse audio
  libraries and Fermata core with the original build's remaining objects.
  Both executables passed the offscreen startup and export checks. This
  verified the public audio libraries with the desktop application. A
  complete build from a fresh recursive clone remains a release check.
- All seven selected native CTest targets passed. These were the three Fermata
  targets, Muse audio, MIDI import/export, notation and playback. The five
  GoogleTest targets passed 344 cases in addition to the two standalone
  suites. MIDI reported 47 disabled cases and notation reported one.
- Both isolated Release suites passed 20 consecutive runs. Both Debug suites
  passed a unity build with MSVC `/W4 /WX`.
- The offscreen check verified notation startup, middle C in Ruby and native
  score output, and rejection of a rest-only Ruby export. The Adeste demo
  exported 52 play events across two threads.
- The desktop build reported Qt header warnings, CMake developer warnings
  and missing third-party debug symbols. No Fermata compilation errors
  remained.

## Follow-up review on 2026-12-18

- The Sonic Pi pre-parser rejected `ring = 1` even in a title comment.
  Export now substitutes a fullwidth equals sign in that comment. The
  file writer omits line indexes for both candidate scripts. Panel
  refreshes keep the saved command when the generated text is unchanged.
- The stored panel ratios, gain and look-ahead now use the same bounds as
  interactive edits. Non-finite values fall back to the registered defaults.
- The Fourier worker transfers its temporary FFT input into the transform.
  The WAV exporter extends a captured period in the output buffer and
  applies the existing fade after repetition. Captures longer than the
  requested output are trimmed.
- An isolated check used Sonic Pi's installed pre-parser and the silent
  Ruby recorder on 45 generated scores. All 44,656 events matched, including
  percussion, chords, repeated passages and microsecond timing variations.
  The file and panel versions produced identical Ruby text. Live audio,
  interactive settings recovery, clipboard behavior and exported WAV
  playback still require manual testing.

## Before publishing

Verify a fresh recursive checkout of the intended commit on Windows, Linux
and macOS. Run the [manual checks](testing.md) with actual audio hardware,
including seeking, looping, resizing and closing windows during playback.
Check the generated Ruby in Sonic Pi and install each package alongside
upstream MuseScore. Native package builds, physical audio, interactive QML,
and the Sonic Pi runtime were outside the automated checks.
