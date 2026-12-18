# Fermata View

The notation page keeps its existing `NotationView` and docking shell. Nested
Qt Quick split views arrange the score and three native painted items. The
application settings service stores visibility, split ratios and analysis
options. The View menu controls the workspace. Fermata applies a transient continuous painting
layout after the tab attaches. The project retains the saved view mode. Turning
the workspace off restores the stored layout.

Fermata View is enabled by default. Palettes, Layout and Properties default
to hidden in this workspace and visible in standard notation. The View menu provides access to them through Palettes, Instruments
and Properties, respectively. Saved settings and dock layouts can retain a
user's previous choices.

## Playback

`FermataViewModel` reads the master notation's `INotationPlayback` origin
events. Their actual timestamps, durations and sounding pitch levels drive the
piano. The playback controller supplies the position. The model filters
percussion and offers instrument and staff selections. The keyboard auditions
through the existing playback controller without entering notes into the score.

A short timer coalesces playback changes. Immutable snapshots hold sorted visual notes
and script events by instrument ID. Changed tracks and tracks whose ordering changed
are rebuilt on the UI thread. A single worker generates and indexes code only while
the panel is open. Revision checks reject stale results after edits and tab switches.
The [Sonic Pi exporter](sonic-pi-export.md) maps each performed event to
an output line in track and onset order. This keeps the timeline searchable
when repeated notes or several note pairs share a single line of Ruby.
The instrument selector and the writer use the same track order, part filter
and sounding pitch conversion. Sustain pedal
release and sound tails are not yet reflected in key illumination. The display
uses the nominal sounding pitch for pitch-bent notes.

## Audio

The desktop GUI registers `FermataAudioModule` in place of the usual audio
module. It calls the base registration and replaces the engine service before
Muse resolves imports. Its `CaptureEngine` derives from Muse's `AudioEngine`,
which preserves the concrete type expected by Muse's RPC controller. It calls
the base implementation once, copies only rendered frames and returns the
original frame count. The driver reads an atomic snapshot of the channel count
and sample rate. It skips a capture if the device format changes mid-call.
The console, WebAssembly and audio stub builds keep their existing setup.

This adapter is the only Fermata production source that includes a private
Muse engine header. When updating the framework, check engine registration,
the output format and `process` semantics in `fermataaudiomodule.cpp`.
Run `fermata_audio_tests` to exercise the registered mixer without a device.
The submodule itself needs no patches.

Fermata View subscribes while playing with an analysis panel enabled.
Each subscriber owns a fixed-capacity packet queue for the first two channels.
Readers share ownership of the registry so they can drain queued packets even
after the engine shuts down. The capture operation makes one attempt to take
the registry flag and never allocates or waits. Only the control thread waits
for the flag when adding or removing a queue. Concurrent producers, registry
changes and full queues can drop visualization data. Windows in the same
process observe the same master mix.

A worker retains a bounded history, selects a channel or mono sum, and falls
back to the stronger channel when the mono sum nearly cancels. It applies a
Hann-windowed radix-2 FFT, normalizes amplitudes, smooths the spectrum and
tracks peaks. YIN estimates pitch from the signal. Harmonic-energy and
stability checks suppress some ambiguous results. The estimate can still be
unreliable on complex or polyphonic material. The reference is A4 = 440 Hz.

The UI receives snapshots under a mutex that the audio callback never uses.
Each packet carries a frame position, channel count and reader generation.
Missing frames, device transitions, loop wraps and seeks invalidate analysis
history. Seeking does not join the analysis thread. Pausing retains the last
snapshot, and stopping at zero clears it. Analysis uses overlapping windows
at approximately 25 updates per second. FFT window duration and audio-device
latency add delay. Device latency is not compensated explicitly.

## Boundaries

The capture registry supports 32 simultaneous readers. The piano roll draws time divisions and does not
yet expose score-aligned beat markers or keyboard zoom. No new third-party
dependency is introduced.
