# Earlier review fixes

> Historical snapshot. See the [current release log](release-log.md) for later changes and tests.


This is a historical snapshot of the submodule implementation. The current
[capture adapter](architecture.md#audio) lives in the parent repository and
uses the upstream framework. See [testing](testing.md) for the current checks.

The capture registry in the Muse submodule fans out audio to independent
single-consumer queues. The audio callback skips work when no readers exist.
Control threads serialize registry changes and wait for an in-flight packet
copy before freeing a reader. The callback never takes the registry mutex.
Visualization data can still be dropped under producer contention or backpressure.
The shared tap does not identify the originating audio engine.

Playback discontinuities use the last position notification and elapsed time.
Pausing retains the last analysis, and stopping at zero clears it. Explicit
Fourier capture reports failure when playback is unavailable, stops or times
out after five seconds.

Pitch detection filters before decimation and uses a longer validation window
when available. Harmonic capture uses a Hann-weighted projection at the
requested frequency after removing DC. Unpitched captures use FFT reconstruction.
FFT WAV export repeats the complete inverse DFT period with fades at the file edges.
These methods remain estimates for noisy or polyphonic signals.

Instrument positions use dynamic programming over occupied strings and fret
spans, preserve the previous hand position and can display a partial chord.
Trumpet and flute notation use the score's
instrument transposition. The fingering charts assume standard tunings and
standard Boehm flute keys.

Sonic Pi export filters master playback tracks by excerpt part IDs. Scripts
use approximate synths and percussion samples. Code highlighting follows
active notes in descending onset order and clears them at their end times.

Fermata uses a distinct application and desktop identifier. The Qt organization
name remains MuseScore, with application-specific settings separated by the
Fermata application name. Portable packaging requires the matching launcher name.

The standalone CTest suite covers queue concurrency and capacity, low pitches,
DC rejection, missing fundamentals, alias rejection, bowed-string ordering,
partial and dense chords, code timelines, excerpt track selection and Sonic Pi
generation. The offscreen smoke script seeds first-launch and welcome settings
in an isolated profile. Playback synchronization, QML interaction and packaging
still require platform-specific acceptance testing.

## Current verification

The normal Windows RelWithDebInfo `MuseScoreStudio` target built and linked
successfully using the short-path configuration with MSBuild node reuse disabled.
Both standalone Release CTest cases passed. Offscreen notation startup, Sonic Pi
export and score export passed with the Qt offscreen plugin supplied.
The analysis benchmark measured about 0.36 ms per 8192-sample frame with
the build idle. Multi-window playback and platform packaging remain untested.

Reader removal can still wait if the audio producer is preempted while
copying a packet. A proposed deferred-reclamation design was rejected by
automatic review because of the risk of use-after-free. It was not applied.

## Earlier verification

The Windows `MuseScoreStudio` RelWithDebInfo build completed successfully.
Both standalone CTest targets passed. The installed executable exported
`demos/adeste.mscx` to a nonempty Sonic Pi script and converted the score to
the current format successfully. Generated package icons were checked for
dimensions and the macOS icon container length was verified.

Offscreen startup was attempted with an isolated profile. A first-run dialog
prevented confirmation of interactive Fermata panel behavior. Live audio,
multi-window playback, seeking, and macOS and Linux packaging remain untested
on their target platforms.

The earlier implementation used the local Muse submodule commit `dc940c1f3`
on the parent branch `codex/fermata-v04`. That commit is no longer required.
