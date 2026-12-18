# Instrument Lab

Open View > Fermata View and use the Instrument Lab selector. Auto chooses a
visualization for recognized guitar, bass guitar, violin, cello, trumpet, flute and drum tracks.
Choose an instrument manually to explore the selected playback track. The piano
view retains the existing falling notes and key audition. Expand opens a larger
demonstration. Click a string position to audition its pitch.

`src/fermata/instrumentlab.*` contains standard tunings, equal-tempered fret
distances and a constrained simultaneous-note resolver. It assigns at most one
note per string and limits hand stretch. Bowed positions require adjacent strings.
Positions are inferred and can differ from a player's choices. The current
resolver uses a fixed starting hand position and does not read tablature, score
fingerings, bowings, capo or alternate tuning. Its fretless display is limited
to two octaves above each open string.

The B♭ trumpet chart covers written F♯3 through C6 and displays the sounding
pitch and inferred harmonic partial. The standard valve combinations follow
the [trumpet chart](https://www.trumpetfingering.com/chart/). The drum display
uses General MIDI note identities and decaying strike indicators.
The closed-G♯ Boehm flute chart covers C4 through C6 with a C foot joint.
Key states follow the [flute chart](https://pipersongbook.com/flute-fingering-chart).

The display uses the existing performed playback timestamps and the existing
note audition controller. Unsupported automatic instrument types currently
fall back to the piano display. Alternate flute fingerings and the third octave
remain unsupported.

## Pitch and routing

The event list accepts MIDI 0–127. The piano retains its physical 88-key
range and fingerings use the nearest semitone. Flute and trumpet diagrams
show the highest written pitch in a chord, using the source instrument's
transposition. Choose an individual track to remove ambiguity in a mixed
ensemble. Pitched diagrams never audition into a drum staff. Explicit
audition remains available when note-entry sounds are turned off.
