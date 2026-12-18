# MuseScore Fermata changelog

## 2026-12-18 · Windows x64 preview on MuseScore 5.0.0

### Score safety

- Ruby export builds the script before replacing an output file. A rejected
  export preserves any previous file in both the converter and Export dialog.
- Fermata View applies continuous layout temporarily. Switching tabs or
  closing the workspace leaves the stored score view alone.
- Local MuseScore 4 projects retain their Save As safeguard after autosave
  recovery and explicit save requests. New scores created from templates
  have their own save state. Export formats cannot become editable score paths.

### Playback and visualization

- Instrument Lab and Sonic Pi share excerpt voice filtering, staff mapping
  and drumset classification. Pitched percussion keeps its notes. Ruby
  preserves fractional MIDI pitches and uses available percussion samples.
- Score edits refresh changed tracks and generate Ruby in the background.
  Track selection follows instrument identity and the score/code split persists.
- Pitch estimation covers low bass B and refines short periods at the device
  sample rate. Analysis starts fresh after gaps, format changes and seeks.
- Fourier previews retain peak envelopes. Increasing a captured harmonic
  count recovers measured amplitudes, and all WAV modes fade at both ends.
- Smart Fit exits on effective manual pans and falls back to centered 100%
  zoom when no system fits. Standard docks default to visible outside Fermata View.

### Distribution

- The desktop uses the public Muse framework pin with capture in the fork.
- Windows packaging creates an MSI, a self-contained WiX setup EXE, a ZIP and
  SHA-256 checksums. The installer leaves existing file and URL defaults alone.
  The Windows packages exclude MNX headers, the static library and local
  build paths from the development package.
- Linux launchers, executable names, resources and manuals use Fermata names.

See the [verification log](docs/fermata/release-log.md) for test scope and limitations.
