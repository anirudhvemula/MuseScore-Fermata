# Fermata View

The notation page keeps its existing `NotationView` and docking shell. Nested
Qt Quick split views arrange the score and three native painted items. The
application settings service stores visibility, split ratios and analysis
options. The View menu controls the workspace. The model saves and restores
the notation display mode when entering and leaving the workspace.

## Playback

`FermataViewModel` reads the master notation's `INotationPlayback` origin
events. Their actual timestamps, durations and sounding pitch levels drive the
piano. The playback controller supplies the position. The model filters
percussion and offers instrument and staff selections. The keyboard auditions
through the existing playback controller without entering notes into the score.

The event representation is refreshed when track data changes. Sustain pedal
release and sound tails are not yet reflected in key illumination. The display
uses the nominal sounding pitch for pitch-bent notes.

## Audio

The Muse framework's `AudioEngine::process` copies the mixed output after
`MixerNode::process` in the normal operation path. Capture is disabled unless
Fermata View is playing with an analysis panel visible. A fixed-capacity
packet queue transfers the first two channels to one consumer. Concurrent
producers and a full queue drop visualization data. No audio buffer is modified.
The audio path performs no analysis, allocation or blocking synchronization.

A worker retains a bounded history, selects a channel or mono sum, and falls
back to the stronger channel when the mono sum nearly cancels. It applies a
Hann-windowed radix-2 FFT, normalizes amplitudes, smooths the spectrum and
tracks peaks. YIN estimates pitch from the signal. Harmonic-energy and
stability checks suppress some ambiguous results. The estimate can still be
unreliable on complex or polyphonic material. The reference is A4 = 440 Hz.

The UI receives snapshots under a mutex that the audio callback never uses.
Playback seeks and document changes restart capture. Pausing retains the last
snapshot, and stopping at zero clears it. Analysis uses overlapping windows
at approximately 25 updates per second. FFT window duration and audio-device
latency add delay. Device latency is not compensated explicitly.

## Boundaries

The capture queue currently supports one UI consumer. Separate application
windows may compete for it. The piano roll draws time divisions and does not
yet expose score-aligned beat markers or keyboard zoom. No new third-party
dependency is introduced.
