"""Verify the two distribution archives together before publishing them."""
import hashlib
import json
from pathlib import PurePosixPath
from zipfile import ZipFile

from sources import ROOT, project_sources
from test_boards import profiles

DIST = ROOT / 'dist'


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def verify(archive, expected, exact=False):
    with ZipFile(archive) as z:
        members = set(z.namelist())
        assert len(members) == len(z.infolist()) and z.testzip() is None, archive
        for name in members:
            path = PurePosixPath(name)
            assert not path.is_absolute() and not {'..', '.git', '.pio', '__pycache__'} & set(path.parts), name
            assert '\\' not in name and ':' not in name and path.name not in ('flash.bin', 'efuse.bin'), name
        if exact:
            assert members == set(expected), members ^ set(expected)
        else:
            for prefix in ('CYD-Studio/source/', 'CYD-Studio/firmware/'):
                assert not [p for p in members - set(expected) if p.startswith(prefix)], prefix
            for item in ('CYD-Studio.exe', '_internal/python312.dll', '_internal/core/cyd_core.dll',
                         '_internal/core/stickc-plus2.dll', '_internal/core/sticks3.dll', '_internal/core/s3-16mb.dll'):
                assert z.getinfo('CYD-Studio/'+item).file_size > 0, item
        for name, path in expected.items():
            assert z.read(name) == path.read_bytes(), name
        print(f'{archive.name}: {len(members)} entries, {len(expected)} files matched byte for byte')


def main():
    if not __debug__:
        raise SystemExit('Verification requires assertions')
    version = json.loads((ROOT/'lib/ArkOS/library.json').read_text(encoding='utf8'))['version']
    ark, studio = DIST/f'ArkOS-{version}.zip', DIST/'CYD-Studio-win64.zip'
    checks = DIST/'SHA256SUMS.txt'
    images = {}
    for line in checks.read_text(encoding='ascii').splitlines():
        sha, name = line.split('  ')
        assert name.startswith('ArkOS-') and name.endswith('.bin') and '/' not in name and '\\' not in name
        assert name not in images and digest(DIST/name) == sha, name
        images[name] = DIST/name
    src = {p.relative_to(ROOT).as_posix(): p for p in project_sources()}
    files = {'ArkOS/'+key: p for key, p in src.items()}
    files.update({'ArkOS/dist/'+name: p for name, p in images.items()})
    files['ArkOS/dist/SHA256SUMS.txt'] = checks
    verify(ark, files, exact=True)
    files = {'CYD-Studio/source/'+key: p for key, p in src.items()}
    files['CYD-Studio/_internal/ark_locale.py'] = src['tools/ark_locale.py']
    for _, (base, _) in profiles():
        files['CYD-Studio/firmware/'+base+'.bin'] = images[base+'.bin']
    for name in ['studio.py', 'device.py', 'preview.py', *[p.name for p in (ROOT/'emulator/cydemu').glob('*.py')]]:
        rel = name if name in ('studio.py','device.py','preview.py') else 'cydemu/'+name
        files['CYD-Studio/_internal/'+rel] = src['emulator/'+rel]
    verify(studio, files)
    sums = ''.join(f'{digest(p)}  {p.name}\n' for p in (ark, studio))
    (DIST/'ARCHIVES-SHA256.txt').write_text(sums, encoding='ascii', newline='\n')
    print(sums, end='')


if __name__ == '__main__':
    main()
