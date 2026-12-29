"""Verify Windows distribution ZIPs or a native Unix Studio archive."""
import argparse
import hashlib
import json
from pathlib import PurePosixPath
import tarfile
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
                         '_internal/core/stickc-plus2.dll', '_internal/core/sticks3.dll', '_internal/core/s3-16mb.dll',
                         '_internal/core/wave.dll', '_internal/core/stick-wave.dll'):
                assert z.getinfo('CYD-Studio/'+item).file_size > 0, item
        for name, path in expected.items():
            assert z.read(name) == path.read_bytes(), name
        print(f'{archive.name}: {len(members)} entries, {len(expected)} files matched byte for byte')


def verify_tar(archive, expected, platform):
    """Check exact contents without extracting untrusted paths or following links."""
    magic = {'linux': b'\x7fELF', 'macos': b'\xcf\xfa\xed\xfe'}[platform]
    suffix = '.so' if platform == 'linux' else '.dylib'
    with tarfile.open(archive, 'r:gz') as tar:
        members = tar.getmembers()
        names = [item.name for item in members]
        if len(set(names)) != len(names) or set(names) != set(expected):
            raise ValueError('Duplicate, missing or unexpected archive entries')
        for item in members:
            path = PurePosixPath(item.name)
            if (not item.isfile() or path.is_absolute() or '..' in path.parts or
                    {'.git', '.pio', '__pycache__'} & set(path.parts) or
                    '\\' in item.name or ':' in item.name or path.name in ('flash.bin', 'efuse.bin')):
                raise ValueError('Unsafe archive entry: '+item.name)
            source = expected[item.name]
            if item.size != source.stat().st_size:
                raise ValueError('Stale archive size: '+item.name)
            with tar.extractfile(item) as stream:
                if item.name.startswith('CYD-Studio/emulator/core/') and item.name.endswith(suffix):
                    if stream.read(4) != magic:
                        raise ValueError('Wrong native library format: '+item.name)
                    stream.seek(0)
                if hashlib.file_digest(stream, 'sha256').hexdigest() != digest(source):
                    raise ValueError('Stale archive contents: '+item.name)
    print(f'{archive.name}: {len(names)} safe entries matched byte for byte ({platform})')


def verify_unix(platform):
    here = ROOT/'emulator'
    paths = list(project_sources())
    for line in (here/'deps.sha256').read_text('ascii').splitlines():
        sha, name = line.split()
        if name.endswith('.dll'):
            continue
        source = here/name
        if digest(source) != sha:
            raise ValueError('Unexpected dependency: '+name)
        paths.append(source)
    suffix = '.so' if platform == 'linux' else '.dylib'
    for name in ('cyd_core', 'stickc-plus2', 'sticks3', 's3-16mb', 'cyd-ui', 'wave', 'stick-wave'):
        paths.append(here/'core'/(name+suffix))
    expected = {'CYD-Studio/'+p.relative_to(ROOT).as_posix(): p for p in paths}
    if len(expected) != len(paths):
        raise ValueError('Duplicate source paths')
    archive = DIST/f'CYD-Studio-{platform}.tar.gz'
    verify_tar(archive, expected, platform)
    print('Standard UI archive: seven native libraries; no native QEMU libraries included')
    print(digest(archive)+'  '+archive.name)


def main():
    if not __debug__:
        raise SystemExit('Verification requires assertions')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--unix', choices=('linux', 'macos'), help='verify a standard native UI archive instead of Windows ZIPs')
    args = parser.parse_args()
    if args.unix:
        verify_unix(args.unix)
        return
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
