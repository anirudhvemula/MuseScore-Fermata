# SPDX-License-Identifier: GPL-3.0-only
"""Launch a deployed Fermata build with an isolated profile and check startup routing."""

import argparse
import json
import os
import re
import shutil
from pathlib import Path
import subprocess
import tempfile
import time
import xml.etree.ElementTree as ET


SCORE = '''<?xml version="1.0" encoding="UTF-8"?>
<museScore version="5.00"><programVersion>5.0.0</programVersion><Score>
<Division>480</Division><Part><Staff id="1"><StaffType group="pitched"><name>stdNormal</name></StaffType></Staff>
<trackName>Piano</trackName><Instrument><longName>Piano</longName><instrumentId>keyboard.piano</instrumentId>
<Channel><program value="0"/></Channel></Instrument></Part>
<Staff id="1"><Measure><voice><Chord><durationType>quarter</durationType>
<Note><pitch>60</pitch><tpc>14</tpc></Note></Chord></voice></Measure></Staff>
</Score></museScore>'''


def check_compact_export(profile, export, ruby, timeout):
    # A repeated phrase followed by a varied melody exercises both encodings
    # inside a single track. Each measure has four quarter notes at 120 BPM.
    tpcs = {60: 14, 62: 16, 64: 18, 65: 13, 67: 15, 69: 17, 71: 19}
    pitches = [60, 62, 64, 65] * 24 + [list(tpcs)[(i * i + i // 3) % 7] for i in range(80)]
    measures = []
    for pos in range(0, len(pitches), 4):
        chords = ''.join('<Chord><durationType>quarter</durationType>'
                         f'<Note><pitch>{p}</pitch><tpc>{tpcs[p]}</tpc></Note></Chord>'
                         for p in pitches[pos:pos + 4])
        measures.append(f'<Measure><voice>{chords}</voice></Measure>')
    source = profile / 'phrases.mscx'
    source.write_text(re.sub(r'<Measure>.*?</Measure>', ''.join(measures), SCORE, flags=re.DOTALL), encoding='utf-8')
    destination = profile / 'phrases.rb'
    if export(source, destination).returncode:
        raise RuntimeError('Repeated score export failed')
    script = destination.read_text(encoding='utf-8')
    if '.times do' not in script or 'seq[' not in script or len(script) >= 4096:
        raise RuntimeError('Repeated score did not produce a compact loop and note sequence')
    if ruby:
        recorder = Path(__file__).with_name('sonicpi_trace.rb')
        result = subprocess.run([str(ruby), str(recorder), str(destination)], capture_output=True,
                                check=True, timeout=timeout)
        tracks = json.loads(result.stdout)
        expected = [(i * 500000, pitch) for i, pitch in enumerate(pitches)]
        if len(tracks) != 1 or [(note[0], note[2]) for note in tracks[0]] != expected:
            raise RuntimeError('Ruby replay changed the pitch order or timing of the test score')
        print(f'Ruby replay passed for {len(pitches)} notes')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    parser.add_argument('--app-name', default='MuseScoreFermata5Development')
    parser.add_argument('--timeout', type=float, default=45)
    parser.add_argument('--platform-plugin-dir', type=Path, help='Qt platform plugins directory, if not deployed')
    parser.add_argument('--standard', action='store_true', help='Start with Fermata View disabled')
    parser.add_argument('--legacy-score', type=Path, help='Open a temporary copy of a 4.x MSCZ for a full autosave interval')
    parser.add_argument('--check-export', action='store_true', help='Also verify Sonic Pi and score exports')
    parser.add_argument('--ruby', type=Path, help='Optional Ruby executable to replay the generated test script')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='fermata-smoke-') as directory:
        profile = Path(directory)
        settings = profile / 'AppData' / 'MuseScore' / (args.app_name + '.ini')
        settings.parent.mkdir(parents=True)
        settings.write_text('[application]\nhasCompletedFirstLaunchSetup=true\n'
                            'welcomeDialogShowOnStartup=false\n[project]\nautoSaveEnabled=true\nautoSaveInterval=1\n'
                            + ('[fermata]\nenabled=false\n' if args.standard else ''),
                            encoding='utf-8')
        score = profile / 'smoke.mscx'
        score.write_text(SCORE, encoding='utf-8')
        opened = score
        if args.legacy_score:
            opened = profile / 'legacy.mscz'
            shutil.copyfile(args.legacy_score, opened)
        env = dict(os.environ, QT_QPA_PLATFORM='offscreen', QT_QUICK_BACKEND='software')
        if args.platform_plugin_dir:
            env['QT_QPA_PLATFORM_PLUGIN_PATH'] = str(args.platform_plugin_dir.resolve())
        with (profile / 'output.log').open('w', encoding='utf-8') as output:
            process = subprocess.Popen([str(args.executable.resolve()), '--debug', '--user-data-dir', str(profile),
                                        '--audio-output-disabled', 'true', str(opened)],
                                       stdout=output, stderr=subprocess.STDOUT, env=env)
            try:
                deadline = time.monotonic() + args.timeout + (70 if args.legacy_score else 0)
                reached = None
                logs = ''
                while time.monotonic() < deadline and process.poll() is None:
                    logs = '\n'.join(p.read_text(encoding='utf-8', errors='replace')
                                     for p in (profile / 'AppData' / 'logs').glob('*.log'))
                    if 'try open uri: musescore://notation' in logs:
                        reached = reached or time.monotonic()
                        if args.legacy_score:
                            if (profile / 'legacy.mscz.autosave').exists() or '[autosave] failed to save' in logs:
                                raise RuntimeError('An untouched legacy score triggered an autosave')
                            if '[autosave] project does not need save' in logs:
                                if opened.read_bytes() != args.legacy_score.read_bytes():
                                    raise RuntimeError('Opening the score changed its contents')
                                print('Untouched legacy project stayed clean through autosave')
                                break
                        elif time.monotonic() - reached > 2:
                            break
                    time.sleep(0.25)
                else:
                    console = (profile / 'output.log').read_text(encoding='utf-8', errors='replace')
                    raise RuntimeError(f'Notation page was not reached. Exit code {process.poll()}\n'
                                       f'{console[-2000:]}\n{logs[-4000:]}')
                if 'try open uri: musescore://firstLaunchSetup' in logs or 'try open uri: musescore://welcome' in logs:
                    raise RuntimeError('A startup dialog blocked the smoke test')
                console = (profile / 'output.log').read_text(encoding='utf-8', errors='replace')
                errors = [line for line in (logs + '\n' + console).splitlines()
                          if re.search(r'\b(?:TypeError|ReferenceError|SyntaxError|RangeError|EvalError)\b|\.qml:\d+(?::\d+)?:.*(?:Error|is not|Cannot)', line)]
                if errors:
                    raise RuntimeError('QML errors:\n' + '\n'.join(errors[-20:]))
                print('Offscreen notation startup passed')
            finally:
                if process.poll() is None:
                    process.terminate()
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
        if args.check_export or args.ruby:
            def export(source, destination):
                return subprocess.run([str(args.executable.resolve()), '--user-data-dir', str(profile),
                                       '--audio-output-disabled', 'true', '-o', str(destination), str(source)],
                                      env=env, capture_output=True, timeout=args.timeout)

            for suffix in ('.rb', '.mscx'):
                destination = profile / ('export' + suffix)
                result = export(score, destination)
                if result.returncode or not destination.exists() or destination.stat().st_size == 0:
                    raise RuntimeError(f'{suffix} export failed with exit code {result.returncode}: '
                                       f'{result.stderr.decode(errors="replace")[-2000:]}')
                if suffix == '.rb':
                    script = destination.read_text(encoding='utf-8')
                    if 'in_thread do' not in script or not re.search(r'^  play 60,', script, re.MULTILINE):
                        raise RuntimeError('Sonic Pi export lost the middle C note')
                elif ET.parse(destination).findtext('.//Note/pitch') != '60':
                    raise RuntimeError('Native score export lost the middle C note')
            timpani = profile / 'timpani.mscx'
            timpani.write_text(SCORE.replace('<Instrument>', '<Instrument id="timpani">')
                               .replace('Piano', 'Timpani').replace('keyboard.piano', 'drum.timpani')
                               .replace('program value="0"', 'program value="47"'), encoding='utf-8')
            target = profile / 'timpani.rb'
            if export(timpani, target).returncode or 'play 60,' not in target.read_text(encoding='utf-8'):
                raise RuntimeError("Tuned percussion did not retain its pitch")
            rests = profile / 'rests.mscx'
            rest = '<Rest><durationType>measure</durationType><duration>4/4</duration></Rest>'
            rests.write_text(re.sub(r'<Chord>.*?</Chord>', rest, SCORE, flags=re.DOTALL), encoding='utf-8')
            if export(rests, profile / 'export-rests.mscx').returncode:
                raise RuntimeError('The rest-only test score could not be converted')
            destination = profile / 'rests.rb'
            result = export(rests, destination)
            if not 0 < result.returncode < 0x80000000 or destination.exists():
                raise RuntimeError(f'Expected a clean rejection of rest-only export, got {result.returncode}')
            sentinel = b"existing script must survive a failed export\n"
            destination.write_bytes(sentinel)
            result = export(rests, destination)
            if not 0 < result.returncode < 0x80000000 or destination.read_bytes() != sentinel:
                raise RuntimeError("Rejected export changed a pre-existing Ruby script")
            if export(score, destination).returncode or b'play 60,' not in destination.read_bytes():
                raise RuntimeError("Successful export did not replace the previous script")
            check_compact_export(profile, export, args.ruby, args.timeout)
            print('Sonic Pi and score exports passed')


if __name__ == '__main__':
    main()
