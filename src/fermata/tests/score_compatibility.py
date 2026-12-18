# SPDX-License-Identifier: GPL-3.0-only
"""Exercise native score migration with real MuseScore 4.7.8 and Fermata binaries."""

import argparse
from pathlib import Path
import os
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile


def read_score(path, version, program):
    with zipfile.ZipFile(path) as archive:
        name, = [n for n in archive.namelist() if n.endswith('.mscx') and '/' not in n]
        root = ET.fromstring(archive.read(name))
    if root.get('version') != version or root.findtext('programVersion') != program:
        raise ValueError(f'Unexpected format or program version in {path.name}')
    return root.find('Score')


def content(score):
    return {
        'parts': len(score.findall('Part')),
        'measures per staff': [len(s.findall('Measure')) for s in score.findall('Staff')],
        'notes': [(n.findtext('pitch'), n.findtext('tpc')) for n in score.iter('Note')],
        'rhythm': [(e.tag, e.findtext('durationType'), e.findtext('dots', '0'))
                   for e in score.iter() if e.tag in ('Chord', 'Rest')],
        'hairpins': len(list(score.iter('HairPin'))),
    }


def check(args, source, folder):
    def convert(app, src, dest):
        env = dict(os.environ, APPDATA=str(folder / 'roaming'), LOCALAPPDATA=str(folder / 'local'))
        command = [str(app.resolve())]
        if app == args.fermata:
            command.extend(['--user-data-dir', str(folder / 'profile'), '--audio-output-disabled', 'true'])
        result = subprocess.run([*command, '-o', str(dest), str(src.resolve())], env=env,
                                cwd=folder, capture_output=True, timeout=120)
        if result.returncode or not dest.is_file() or not dest.stat().st_size:
            raise RuntimeError(f'{src.name} to {dest.name} failed ({result.returncode}): '
                               f'{(result.stdout + result.stderr)[-1500:]!r}')

    original = folder / 'original.mscz'
    migrated = folder / 'migrated.mscz'
    reopened = folder / 'reopened.mscz'
    convert(args.studio, source, original)
    before = original.read_bytes()
    expected = content(read_score(original, '4.70', '4.7.8'))
    if not expected['notes']:
        raise ValueError('Choose a score with notes')
    convert(args.fermata, original, migrated)
    convert(args.fermata, migrated, reopened)
    for path in (migrated, reopened):
        actual = content(read_score(path, '5.00', '5.0.0'))
        for key, value in expected.items():
            if actual[key] != value:
                raise ValueError(f'{source.name} changed {key} in {path.name}')
    if before != original.read_bytes():
        raise ValueError('4.7.8 source was modified')
    print(f"{source.name}: {len(expected['notes'])} notes, {expected['parts']} parts, "
          f"{expected['hairpins']} hairpins passed", flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('studio', type=Path)
    parser.add_argument('fermata', type=Path)
    parser.add_argument('scores', nargs='+', type=Path)
    args = parser.parse_args()
    for source in args.scores:
        with tempfile.TemporaryDirectory(prefix='fermata-478-') as directory:
            check(args, source, Path(directory))
