# SPDX-License-Identifier: GPL-3.0-only
"""Verify WiX Burn, CPack MSI and ZIP contents without installing software."""

import argparse
from collections import Counter
import hashlib
from pathlib import Path
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile


def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def verify(args):
    msi, = args.release.glob('MuseScoreFermata-*.msi')
    bootstrapper = msi.with_name(msi.stem + '-setup.exe')
    archive = msi.with_suffix('.zip')
    manifest = (args.release / 'SHA256SUMS.txt').read_text(encoding='ascii').splitlines()
    if sorted(manifest) != sorted(f'{digest(p)}  {p.name}' for p in (msi, bootstrapper, archive)):
        raise ValueError('Release checksums do not match the artifacts')
    with tempfile.TemporaryDirectory(prefix='fermata-package-') as tmp:
        tmp = Path(tmp)
        def extract(source, target, *options):
            result = subprocess.run([str(args.dark), '-nologo', '-x', str(target), *options, str(source)],
                                    capture_output=True, timeout=300)
            if result.returncode:
                raise RuntimeError((result.stdout + result.stderr).decode(errors='replace')[-2000:])

        extract(bootstrapper, tmp / 'bundle')
        embedded = tmp / 'bundle' / 'AttachedContainer' / msi.name
        if digest(embedded) != digest(msi):
            raise ValueError('Setup does not embed the published MSI')
        print('Release SHA-256 manifest and embedded MSI verified', flush=True)
        extract(msi, tmp / 'msi', '-o', str(tmp / 'product.wxs'))
        xml = ET.parse(tmp / 'product.wxs')
        for row in xml.iter():
            key = row.get('Key', '').lower()
            if key in {r'software\classes\musescore', r'software\classes\.mscz',
                       r'software\classes\.mscx', r'software\classes\.mscs', r'software\classes\.mscz~'}:
                raise ValueError(f'Unexpected global association: {key}')
            if 'RegisterUpdateTask' in row.get('Id', ''):
                raise ValueError('Unexpected update task')
        payload = tmp / 'msi' / 'File'
        files = {p.relative_to(args.runtime).as_posix(): p for p in args.runtime.rglob('*') if p.is_file()}
        required = {'bin/MuseScoreFermata5.exe', 'bin/platforms/qwindows.dll', 'bin/platforms/qoffscreen.dll',
                    'bin/Qt6Core.dll', 'qml/QtQuick/qmldir', 'LICENSE.txt'}
        if not required.issubset(files) or 'bin/MuseScoreStudio5.exe' in files:
            raise ValueError('Unexpected runtime layout')
        if len(list(payload.iterdir())) != len(files):
            raise ValueError('MSI and runtime file counts differ')
        with zipfile.ZipFile(archive) as z:
            names = {item.filename.removeprefix('./'): item for item in z.infolist() if not item.is_dir()}
            if files.keys() != names.keys():
                raise ValueError('ZIP and runtime file lists differ')
            msi_ids = {row.get('Id') for row in xml.findall('.//{*}File')}
            expected = {name: digest(path) for name, path in files.items()}
            installed = Counter(digest(payload / file_id) for file_id in msi_ids)
            if installed != Counter(expected.values()):
                raise ValueError('MSI payload differs from deployment')
            for name, checksum in expected.items():
                with z.open(names[name]) as item:
                    if hashlib.file_digest(item, 'sha256').hexdigest() != checksum:
                        raise ValueError(f'ZIP content mismatch for {name}')
        print(f'All {len(files)} runtime files match the MSI and ZIP. Registration checks passed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('release', type=Path)
    parser.add_argument('runtime', type=Path)
    parser.add_argument('dark', type=Path, help='WiX 3 dark.exe')
    verify(parser.parse_args())
