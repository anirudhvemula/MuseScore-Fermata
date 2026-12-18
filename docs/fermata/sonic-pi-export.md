# Sonic Pi export

Use File > Export and select Sonic Pi Ruby Script, or open Sonic Pi Code in
Fermata View to inspect and save the generated script. Score + Code displays
both views. The code is read-only. During playback the view follows the most
recent generated note line. Repeated passages revisit the same lines and
compact rows can represent several notes.

## Playing a large score

1. In Fermata View, open **Sonic Pi Code** and choose **Save**.
2. Choose **Copy run_file** after the save succeeds.
3. Paste that single line into an empty Sonic Pi buffer and press **Run**.

For a file saved via **File > Export**, type the command with the actual
absolute path. Use forward slashes on Windows.

```ruby
run_file 'D:/Music/My score.rb'
```

Keep the file at that location. Save again after editing the score.
**Copy** still copies the entire script. The panel suggests file playback
at 8,192 characters as a precaution. The usable editor buffer size depends
on the Sonic Pi version and platform. See the
[Sonic Pi discussion of large buffers](https://in-thread.sonic-pi.net/t/buffer-limit-when-loading-files/1730).
File playback bypasses the editor transfer limit. Sonic Pi still needs enough
memory to load the script and enough CPU and audio capacity for its voices.

## Automatic compression

The exporter looks for consecutive repeats of phrases up to 256 events
long per track. It emits finite [`times` loops](https://sonic-pi.net/tutorial-05.html)
and handles the initial rest separately when it differs from the delay
between repeats. It preserves variations in pitch, timing, note length,
amplitude and instrument. There is no timing quantization.

The generator compares the sizes of two scripts. One uses direct `play`
and `sample` calls. The other stores recurring combinations of wait time,
duration, level and instrument in a shared `steps` table. Each `seq` line
lists pairs of MIDI pitch and zero-based table index. Zero wait means
simultaneous events, and a zero duration selects a percussion sample.
The smaller script is used for display, copying and export. Both forms
disable per-note debug logging with `use_debug false`.

## Playback semantics

The adapter reads MuseScore's performed playback events, preserving their
microsecond timestamps and sounding MIDI pitches. The generator schedules
each track in a finite `in_thread` block at 60 BPM, so one beat is one second.
Simultaneous notes share an onset. Titles are confined to sanitized comments,
and synth names come from an allowlist. Sonic Pi checks even comments for
assignments to built-in names. The title comment uses a fullwidth equals
sign so a title such as `ring = 1` cannot trigger that check. The score
metadata stays unchanged. Instrument mappings are approximate.
Recognized General MIDI drums use built-in samples from the
[Sonic Pi sample reference](https://github.com/sonic-pi-net/sonic-pi/blob/dev/etc/doc/cheatsheets/samples.md).
Unmapped percussion is omitted. If a score or part has no playable events,
the code panel disables copying and saving, and the writer returns an error
instead of exporting a file containing only comments and setup. Dynamics use
the performed nominal level.

The file writer skips the event-to-line indexes used for highlighting.
The code panel retains those indexes and refreshes them when playback
events change. If the Ruby text stays identical, the panel keeps its saved
`run_file` command and avoids rebuilding the displayed list of lines.
Performance events determine repeat and tie behavior. Source-element
navigation, export scope and mapping options remain open.

The DSL was checked against the [official threading tutorial](https://sonic-pi.net/tutorial-05.html)
and [Sonic Pi synth reference](https://github.com/sonic-pi-net/sonic-pi/blob/dev/etc/doc/cheatsheets/synths.md).
An installed Sonic Pi runtime is needed for execution. The generated scripts
do not require Ruby inside MuseScore.

## Event and file handling

Fermata filters excerpt events using the master staff and voice mapping.
It uses drum samples only for drumset instruments. Timpani and other pitched
percussion retain their sounding MIDI pitches, including fractional pitches.
General MIDI 60–66 use a high tom approximation. The export dialog, command
line and code panel replace a destination only after script generation and
file commit succeed. Use Export for Ruby. Save requires an editable score path.
