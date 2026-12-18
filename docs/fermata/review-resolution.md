# Review fixes

> Historical snapshot. See the [current release log](release-log.md) for later changes and tests.


## Playback and instruments

Fermata resets capture on controller seek notifications. Ordinary position
updates can arrive in batches and no longer trigger a reset. Loop boundaries
handled inside the audio engine do not emit this controller notification.
Instrument charts exclude percussion and use written pitch for transposing
winds. Audition uses the segment near the current playback position.
Audition still follows MuseScore's “Play notes when editing” preference.

## Analysis and synthesis

Pitch analysis accepts a wider register and quieter input. Harmonic
validation allows tolerance to grow with the partial number while limiting
overlap with adjacent harmonics. Pitch estimation remains monophonic.
Fourier synthesis respects the sample rate, and captured harmonic edits
retain the instrument analysis mode. Bin selection includes DC in its count.
Sonic Pi gain normalization counts only harmonics that can be emitted.
Percussion samples are approximations.

## Windows and layout

The engine and its readers share the capture registry. Removing a reader
waits for any in-progress producer before freeing the queue. The callback
skips a busy registry. See [the audio adapter](architecture.md#audio).

The score and code split retains its proportion while resizing. Code follows
the active line when the line changes and the list is not being moved.
The audio tap and shared settings remain process-wide. Independent audio
capture and preferences across simultaneous windows require a context-specific
audio routing and settings design.

## Packaging

Windows uses a separate upgrade code and file association identifiers.
Linux and macOS retain the `mscore` executable for compatibility. The
`musescore` URL scheme and score MIME types remain shared with upstream
because existing documents and links use them. Test installation alongside
upstream MuseScore before shipping packages. Platform installers and macOS
signing require their respective native environments.
