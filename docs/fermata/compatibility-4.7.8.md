# MuseScore Studio 4.7.8 compatibility

Keep the original 4.x score. Open it in Fermata and save to a separate
file. To send edits back to Studio 4.7.8, export MusicXML and check the
result in Studio. Layout, playback settings and other application-specific
details may change during interchange.

## Native files and Save

Studio 4.7.7 and 4.7.8 both write format 4.70. On the 5.0 development
baseline (`cd76be8e8a`), `RWRegister` directs 4.70 to `Read460`.
The writer emits 5.00. Studio 4.7.8 normally rejects versions above 4.70
in `MscLoader`. Changing the XML version alone would misrepresent the data.

For local 4.x scores, ordinary Save opens the local Save As dialog with
“ - Fermata 5” appended to the suggested base name. Cancel leaves the
original alone. Choosing the original path explicitly can still overwrite
it. A successful Save or Save As switches the active document to the
chosen file. The project remembers the upgrade requirement independently
of the live score version because autosave and Save a Copy also invoke
the writer. Opening an older score alone does not mark it edited.

The local save scenario also asks for a location on explicit-path Save requests
for older projects. Recovery reads the original file's metadata, even if the
autosave was written by version 5. An unknown original version also triggers
Save As. Template-derived documents start as new projects. Cloud saves,
external plug-ins and explicit CLI conversion destinations have separate flows.
Never use the source file as the destination of a conversion.

## Release review

Reviewed `v4.7.7..v4.7.8` against the development branch.

- The three engraving changes (41b00a4ebc, 9c784df32d, 876364659f)
  address placeholder parents and stale spanner segments. In 5.0,
  `DummyParent` has no placeholder segment and `Spanner::~Spanner`
  deletes its owned segments. The engraving ownership tests cover this
  architecture. No 4.x ownership patch was applied.
- The six MuseHub and sound catalogue changes concern launching apps,
  links, library selection and Linux visibility. They do not change the
  native score format. They remain separate from this migration work.
- The remaining four commits update translations and release metadata.
  Fermata retains the 5.0 version and its existing branding.

## Repeat the Windows checks

Use the [official 4.7.8 release](https://github.com/musescore/MuseScore/releases/tag/v4.7.8)
and a deployed 5.0.0 Fermata build. Run from the repository root with
the paths adjusted for the two executables.

```powershell
python src/fermata/tests/score_compatibility.py `
  'msvc.build/audit478/extracted/MuseScore 4/bin/MuseScore4.exe' `
  msvc.build/short/rc-install/bin/MuseScoreFermata5.exe `
  demos/adeste.mscx demos/Dynamic_Strings.mscx demos/Reunion.mscz
```

The test generates genuine 4.7.8 MSCZ files, saves and reopens them in
Fermata, checks both program and format versions, compares note pitch and
spelling, chord/rest duration types and dots, measure counts per staff,
part and hairpin counts, and verifies the original bytes. The converter
uses explicit paths. The project scenario tests exercise explicit and interactive saves,
recovery provenance, cancellation and Ruby export to a temporary file.

All 11 repository demos passed after resaving in 4.7.8 (21,479 notes,
191 hairpins). The Windows RelWithDebInfo build and nine selected CTest
suites passed, including save-routing and recovery tests.

Studio rejected the native 5.00 Adeste conversion (exit 1320, no output).
The same demo exported to MusicXML and reopened in Studio preserved the
checked musical fields. These checks do not prove layout or audio fidelity.
Before release, manually check a score with linked parts, hairpin editing,
undo, autosave recovery and the first and subsequent Save dialogs.
