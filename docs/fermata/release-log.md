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

## Limits of this verification

A clean-machine interactive install, upgrade and uninstall still need a
Windows test environment. Live audio hardware, multi-window playback under
load, screen-reader interaction, focus inside expanded editors, listening
in Sonic Pi and visual comparison of complex layouts need manual checks.
The capture adapter uses a private framework class. The tested build links
static Muse modules. Shared-library debug configurations, Linux, FreeBSD
and macOS were not built. Review [testing](testing.md) before publishing.
