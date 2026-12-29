"""Offline checks for native QEMU package validation and compatibility messages."""
from hashlib import sha256
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import native_deps as deps
from cydemu import machine


class NativeDependencies(unittest.TestCase):
    def test_pinned_digests(self):
        for name, digest, libraries in deps.PACKAGES.values():
            self.assertNotIn('/', name)
            for value in (digest, *libraries.values()):
                self.assertRegex(value, r'^[0-9a-f]{64}$')

    def test_linux_extraction_and_tamper(self):
        body = b'local package fixture'
        library = b'local native library fixture'
        digest = lambda data: sha256(data).hexdigest()
        packages = {'linux': ('fixture.deb', digest(body), {'libqemu-xtensa.so': digest(library)})}
        with tempfile.TemporaryDirectory() as temp:
            here = Path(temp)/'emulator'
            work = Path(temp)/'work'
            work.mkdir()
            package = work/'fixture.deb'
            package.write_bytes(body)
            def extract(args, check):
                self.assertEqual(args[:2], ['dpkg-deb', '--extract'])
                target = args[-1]/'usr/lib/picsimlab/qemu/libqemu-xtensa.so'
                target.parent.mkdir(parents=True)
                target.write_bytes(library)
            with patch.object(deps, 'HERE', here), patch.object(deps, 'WORK', work), \
                    patch.object(deps, 'PACKAGES', packages), patch.object(deps.sys, 'platform', 'linux'), \
                    patch.object(deps.platform, 'machine', return_value='x86_64'), \
                    patch.object(deps.subprocess, 'run', side_effect=extract) as run:
                deps.prepare(False)
                out = here/'vendor/qemu'
                self.assertEqual((out/'libqemu-xtensa.so').read_bytes(), library)
                self.assertEqual((out/'native.sha256').read_text().split()[0], digest(library))
                package.write_bytes(body+b'changed')
                with self.assertRaisesRegex(ValueError, 'Unexpected SHA-256'):
                    deps.prepare(False)
                self.assertEqual(run.call_count, 1)
                self.assertEqual((out/'libqemu-xtensa.so').read_bytes(), library)

    def test_unsupported_architecture(self):
        with patch.object(deps.sys, 'platform', 'linux'), \
                patch.object(deps.platform, 'machine', return_value='aarch64'):
            with self.assertRaisesRegex(ValueError, 'No pinned QEMU package'):
                deps.prepare(False)

    def test_macos_gate_without_loading_library(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            lib = root/'libqemu-xtensa.dylib'
            with patch.object(machine, 'QEMU_DIR', root), patch.object(machine, 'QEMU_LIB', lib), \
                    patch.object(machine.sys, 'platform', 'darwin'), \
                    patch.object(machine.platform, 'machine', return_value='arm64'), \
                    patch.object(machine.platform, 'mac_ver', return_value=('15.7', (), '')):
                self.assertIn('not installed', machine.qemu_requirement())
                lib.touch()
                (root/'NATIVE-SOURCE.txt').touch()
                self.assertIn('macOS 26', machine.qemu_requirement())
                with patch.object(machine.platform, 'mac_ver', return_value=('26.0', (), '')):
                    self.assertEqual(machine.qemu_requirement(), '')
                with patch.object(machine.platform, 'machine', return_value='x86_64'):
                    self.assertIn('Apple Silicon', machine.qemu_requirement())


if __name__=='__main__':
    unittest.main()
