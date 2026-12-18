# Fourier Studio

During playback, Fourier Studio and Waveform Reconstructed show a live
approximation using the 32 highest-energy bins, including DC and Nyquist
as candidates. Interior bins include the energy of their conjugates. Comparison
overlays the original and reconstruction and plots the residual separately.
The display uses a shared adaptive gain, shown with the comparison metrics.
Harmonic Analyzer displays up to 16 spectral peaks and labels harmonics when
a stable fundamental is detected. Polyphonic audio may have no single stable
fundamental. The worker updates Fourier frames approximately every 160 ms.
The displayed time span is up to 30 ms. Frames use an unwindowed FFT, so
spectral leakage can affect peak estimates and reconstruction accuracy.
Stopping playback clears the live displays. The expanded studio remains an
editable synthesizer and can capture a frame explicitly.

In Fermata View, choose Fourier Studio from the lower-right analysis selector,
then Expand. Set the fundamental and harmonic count, choose a mathematical
preset, or edit the selected harmonic's amplitude, phase and enabled state.
Solo and enable/disable all change the current selection. Save and load JSON
presets or export a 16-bit mono WAV. The WAV uses a conservative gain and peak
scaling. Sonic Pi export generates simultaneous sine voices with approximate
amplitudes. It does not preserve oscillator phase. Preset and Sonic Pi export
use the harmonic editor. In FFT reconstruction mode, export the filtered
frame as WAV. A harmonic script requires at least one playable component.

Capture while score playback is running. The capture is taken from the existing
visualization buffer, with its actual sample rate. Instrument analysis estimates
harmonic coefficients by projecting a Hann-windowed signal onto multiples
of the estimated fundamental. Leakage and pitch estimation
can affect the result. FFT reconstruction retains complex coefficients and a
selectable low-pass range, including DC and Nyquist. It reconstructs a single
unwindowed frame. Continuous overlap-add processing is not implemented.

`FourierStudio` synthesizes sine components below Nyquist and implements a
normalized inverse radix-2 FFT. The residual is the aligned captured frame minus
the reconstruction. Metrics are undefined for silent signals and are displayed
as such. The live capture worker performs transforms outside the audio callback.
Synthesis is currently rendered for display and file export. In-app audio
audition and continuous click-free oscillator playback remain to be integrated.

## Preview and export details

Time buckets retain their minimum and maximum in sample order. This displays
a peak envelope even when the signal oscillates several times per pixel.
Residuals are computed before reducing the display data. Increasing the
harmonic count in Instrument Analysis measures new rows from the capture
and keeps edits to existing rows. WAV output fades its first and last 256
samples in every mode.
