"""Offline archive-validation fixtures; never create distribution artifacts."""
from io import BytesIO
from pathlib import Path
import tarfile
import tempfile
import unittest

from verify_archives import ROOT, verify_tar


class UnixArchives(unittest.TestCase):
    def setUp(self):
        (ROOT/'.pio').mkdir(exist_ok=True)
        self.temp = tempfile.TemporaryDirectory(dir=ROOT/'.pio')
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name)
        source = root/'source'
        source.write_bytes(b'license text')
        native = root/'native'
        native.write_bytes(b'\x7fELFnative fixture')
        self.expected = {'CYD-Studio/LICENSE': source, 'CYD-Studio/emulator/core/wave.so': native}
        self.archive = root/'fixture.tar.gz'

    def pack(self, change=None):
        with tarfile.open(self.archive, 'w:gz') as tar:
            entries = [(name, source.read_bytes()) for name, source in self.expected.items()]
            if change:
                entries = change(entries)
            for name, data in entries:
                entry = tarfile.TarInfo(name)
                if data is None:
                    entry.type = tarfile.SYMTYPE
                    entry.linkname = 'LICENSE'
                    tar.addfile(entry)
                else:
                    entry.size = len(data)
                    tar.addfile(entry, BytesIO(data))

    def test_exact_contents(self):
        self.pack()
        verify_tar(self.archive, self.expected, 'linux')

    def test_missing_extra_and_duplicate(self):
        for change in (lambda e: e[:-1], lambda e: e+[('CYD-Studio/extra', b'x')], lambda e: e+[e[0]]):
            with self.subTest(change=change):
                self.pack(change)
                with self.assertRaises(ValueError):
                    verify_tar(self.archive, self.expected, 'linux')

    def test_links(self):
        self.pack(lambda e: [(e[0][0], None), e[1]])
        with self.assertRaisesRegex(ValueError, 'Unsafe'):
            verify_tar(self.archive, self.expected, 'linux')

    def test_unsafe_paths(self):
        for name in ('/LICENSE', '../LICENSE', 'CYD-Studio/../LICENSE', 'C:\\LICENSE',
                     'CYD-Studio/.pio/data', 'CYD-Studio/flash.bin', 'CYD-Studio/efuse.bin'):
            with self.subTest(name=name):
                source = next(iter(self.expected.values()))
                self.pack(lambda e: [(name, source.read_bytes())])
                with self.assertRaisesRegex(ValueError, 'Unsafe'):
                    verify_tar(self.archive, {name: source}, 'linux')

    def test_stale_size_and_contents(self):
        for data in (b'short', b'LICENSE TEXT'):
            with self.subTest(data=data):
                self.pack(lambda e: [(e[0][0], data), e[1]])
                with self.assertRaisesRegex(ValueError, 'Stale'):
                    verify_tar(self.archive, self.expected, 'linux')

    def test_native_format(self):
        self.expected['CYD-Studio/emulator/core/wave.so'].write_bytes(b'MZwrong fixture!')
        self.pack()
        with self.assertRaisesRegex(ValueError, 'Wrong native'):
            verify_tar(self.archive, self.expected, 'linux')

    def test_macos_format(self):
        source = self.expected.pop('CYD-Studio/emulator/core/wave.so')
        source.write_bytes(b'\xcf\xfa\xed\xfenative fixture')
        self.expected['CYD-Studio/emulator/core/wave.dylib'] = source
        self.pack()
        verify_tar(self.archive, self.expected, 'macos')


if __name__ == '__main__':
    unittest.main()
