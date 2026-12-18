# Windows preview verification · 18 December 2026

This log covers the Fermata changes on MuseScore Studio cd76be8e8a. The
application reports 5.0.0 and writes score format 5.00. The packaging version
is 5.0.0.0. This is an unsigned preview of a development branch.

## Source and build

- The parent repository pins muse to ee692778bc, muse_deps to 944995df0a and
  dev-docs to 7d9264e685. The capture implementation lives in src/fermata.
  A recursive checkout does not require a private audio branch.
- The desktop build uses MSVC x64, Visual Studio 18 2026, Qt 6.11.2 and
  RelWithDebInfo. Reusing the short-path build cache avoids long Windows paths.
  An initial build exhausted memory. Limiting concurrent projects and compiler
  workers to two each resolved the failures.
- The standalone Release suites passed. The native test run used explicit
  Qt plugin directories because six upstream test executables failed during
  startup without them.

## Findings and regression coverage

| Area | Changes and verification |
| --- | --- |
| Export and Save | The converter and Export dialog commit Ruby only after generation succeeds. Tests cover failed replacement of an existing file, rest-only input, successful replacement, and rejection of an export as a score path. |
| Legacy projects | Recovery checks the original metadata. Unknown versions also prompt for a new save location. Local explicit saves follow the same safeguard. Templates clear the upgrade flag. Tests cover cancellation, selecting a new file and recovery of a 4.70 original. |
| View state | Continuous layout is temporary. A deployed UI test found a QML scope error that syntax checking missed. The page now owns the model shared by the docks and central workspace. |
| Playback | Staff and voice filtering use the excerpt track map. Instrument identity keeps selections stable. Tuned percussion uses pitch. All ten drum sample names exist in the installed Sonic Pi library. The keyboard avoids auditioning into drum staves. |
| Analysis | The high-frequency sweep and bass tests passed at 44.1, 48 and 96 kHz within two cents. Device changes, overflows, seeks and loop wraps invalidate analysis history. Queue tests exercise independent consumers and dropped packets. |
| Editing | Changed tracks are cached independently. Ruby generation runs on immutable data on one worker. Old revisions cannot replace newer output. |
| Display | The waveform labels its actual sample span. Fourier previews keep extrema, harmonic expansion restores measured rows and all WAV modes fade at the endpoints. Smart Fit tests cover fallback positioning and navigation. |
| Installation | The Windows installer uses a fork-specific identity, avoids taking over existing default associations and omits the upstream scheduled update task. Linux commands, resources, manual pages and launcher names use a Fermata suffix. |

## Results on the release build

The Windows executable was built from `b871f6e8d5`. The packaging filter,
verifier and corresponding instructions are in `111cef3f11`. The build used
the existing local MSVC cache. A separate local checkout resolved all three
submodule commits and built both standalone Release suites from scratch.
Both passed. The full desktop build was incremental.

- **Native tests** — All nine selected CTest targets passed. They covered
  the project, converter, notation, playback, MIDI, Muse audio, Fermata
  mixer, analysis and lab. Seven targets ran 694 GoogleTest cases. The
  analysis and lab programs ran their own checks. The 47 disabled MIDI
  cases and one disabled notation case were excluded.
- **Desktop** — The deployed application launched with and without Fermata
  View using an isolated profile, software rendering and no Qt SDK on PATH.
  An untouched 4.7.8 score remained clean through the autosave timer.
  Exports retained middle C and pitched timpani. A rest-only export left
  existing Ruby code intact and did not create an empty file at a new path.
  A subsequent successful export replaced the old script.
- **Compatibility** — All 11 repository demos were resaved in Studio 4.7.8,
  migrated and reopened in Fermata. The checks compared 21,479 notes,
  191 hairpins, durations, parts and staff measure counts. The original
  4.7.8 files stayed byte-identical. The Studio binary lacks an offscreen
  Qt plugin, so the interchange check was rerun with its Windows plugin.
  Studio rejected native 5.00 Adeste and accepted the corresponding
  MusicXML with the checked fields intact. See [compatibility](compatibility-4.7.8.md).
- **Exports** — The 176-note fixture passed onset and pitch comparisons.
  Sonic Pi's bundled Ruby ran all 11 generated demo scripts through the
  silent recorder. They contained 37,955 events across 470,374 bytes.
  The recorder checked event ordering within each track, envelopes and
  sample names. Fugue_1 produced four PNG pages. This checked output
  generation without judging engraving quality.

## Windows packages

WiX 3.14.1 and CPack produced the x64 MSI and setup EXE. The setup bundle
contains the exact standalone MSI. The MSI and ZIP matched all 2,471
runtime files by path and SHA-256. The packages exclude 24 development
headers, one static library and a pkg-config file containing build paths.
The default program registrations, App Paths key and application shortcut
targets passed the checks in [the package verifier](../../src/fermata/tests/verify_windows_package.py).
The extracted ZIP started in a new directory with spaces in its name and
passed score export and the 176-note Ruby replay without a Qt SDK on PATH.

WiX emitted six warnings. ICE40 concerns the explicit reinstall mode and
ICE61 concerns upgrades between builds of the same version. ICE69 concerns
shortcuts referencing another component and ICE90 concerns the Start menu
location if installation scope changes. Test repair, replacement, shortcut
behavior and uninstall in a clean Windows VM before public distribution.

### SHA-256 for this unsigned preview

The first three entries match the release manifest. The last identifies
the executable inside the packages. Signing or rebuilding changes the hashes.

~~~text
0dd15551244a505e3d1752db4df104f5105208fc2a5cafe62f61bab8c222564e  MuseScoreFermata-5.0.0.0-win64.msi
f041853ee8c227073a9e749c061b9a86de34e82d810c0236694ece50b4c4f193  MuseScoreFermata-5.0.0.0-win64-setup.exe
341a44fe06ddfa79880250b79e7e1ac413bd69cf67bee0b0eb3053bcd8d1b0af  MuseScoreFermata-5.0.0.0-win64.zip
6ed04af4d8821f7ca73a5b43c54bd37d6071a1f520e7a968978805277006454f  bin/MuseScoreFermata5.exe
~~~

## Limits of this verification

A clean-machine interactive install, upgrade and uninstall still need a
Windows test environment. Live audio hardware, multi-window playback under
load, screen-reader interaction, focus inside expanded editors, listening
in Sonic Pi and visual comparison of complex layouts need manual checks.
The capture adapter uses a private framework class. The tested build links
static Muse modules. Shared-library debug configurations, Linux, FreeBSD
and macOS were not built. Review [testing](testing.md) before publishing.
