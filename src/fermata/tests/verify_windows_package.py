# SPDX-License-Identifier: GPL-3.0-only
"""Verify WiX Burn, CPack MSI and ZIP contents without installing software."""

import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile
import xml.etree.ElementTree as ET
import zipfile


def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def msi_layout(xml):
    root = xml.find(".//{*}Directory[@Id='ProgramFiles64Folder']/{*}Directory[@Id='INSTALL_ROOT']")
    if root is None or root.get('Name') != 'MuseScoreFermata5':
        raise ValueError('Unexpected application install directory')
    paths = {}

    def visit(directory, prefix):
        for item in directory.findall('{*}Component/{*}File'):
            name = prefix + item.attrib['Name']
            if name in paths:
                raise ValueError(f'Duplicate MSI path: {name}')
            paths[name] = item.attrib['Id']
        for child in directory.findall('{*}Directory'):
            visit(child, prefix + child.attrib['Name'] + '/')

    visit(root, '')
    if len(paths) != len(xml.findall('.//{*}File')):
        raise ValueError('MSI installs files outside the runtime tree')
    app = paths.get('bin/MuseScoreFermata5.exe')
    if not app:
        raise ValueError('Application missing from bin')
    shortcuts = {item.get('Directory') for item in xml.findall('.//{*}Shortcut')
                 if item.get('Target') == f'[#{app}]'}
    if not {'DesktopFolder', 'PROGRAM_MENU_FOLDER'}.issubset(shortcuts):
        raise ValueError('Application shortcut targets missing')
    key = r'software\microsoft\windows\currentversion\app paths\musescorefermata5.exe'
    if not any(row.get('Key', '').lower() == key and row.get('Value') == r'[INSTALL_ROOT]bin\MuseScoreFermata5.exe'
               for row in xml.findall('.//{*}RegistryValue')):
        raise ValueError('Wrong executable registered in App Paths')
    return paths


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
        files = {}
        for path in args.runtime.rglob('*'):
            name = path.relative_to(args.runtime).as_posix()
            if name.startswith('include/mnxdom/') or name in ('lib/mnxdom.lib', 'lib/pkgconfig/mnxdom.pc'):
                continue
            if path.is_file():
                files[name] = path
        required = {'bin/MuseScoreFermata5.exe', 'bin/platforms/qwindows.dll', 'bin/platforms/qoffscreen.dll',
                    'bin/Qt6Core.dll', 'qml/QtQuick/qmldir', 'LICENSE.txt'}
        if not required.issubset(files) or 'bin/MuseScoreStudio5.exe' in files:
            raise ValueError('Unexpected runtime layout')
        if len(list(payload.iterdir())) != len(files):
            raise ValueError('MSI and runtime file counts differ')
        installed = msi_layout(xml)
        if files.keys() != installed.keys():
            raise ValueError(f'MSI paths differ from runtime: {files.keys() ^ installed.keys()}')
        with zipfile.ZipFile(archive) as z:
            names = {item.filename.removeprefix('./'): item for item in z.infolist() if not item.is_dir()}
            if len(names) != sum(not item.is_dir() for item in z.infolist()):
                raise ValueError('Duplicate ZIP entries')
            if files.keys() != names.keys():
                raise ValueError('ZIP and runtime file lists differ')
            for name, path in files.items():
                checksum = digest(path)
                if digest(payload / installed[name]) != checksum:
                    raise ValueError(f'MSI content mismatch for {name}')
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
