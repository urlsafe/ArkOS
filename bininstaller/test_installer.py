"""Offline tests. Neither a network connection nor an ESP is needed."""
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import tempfile
import tkinter as tk
import unittest
from unittest.mock import Mock, patch

import catalog
from downloads import Library, get
from flash import install
from installer import Window


def synthetic(board, edition):
    _, chip, size = catalog.BOARDS[board]
    data = bytearray(0x10000 + 1000000)
    for start in (0 if chip == 'ESP32-S3' else 4096, 0x10000):
        data[start] = 0xe9
        data[start+3] = (size.bit_length()-1) << 4
        data[start+12] = 9 if chip == 'ESP32-S3' else 0
    data[0x8000:0x8002] = b'\xaa\x50'
    data.extend(f'{catalog.VERSION}\0ArkOS-{edition}\0ArkOS-target:{board};'.encode())
    if edition != 'Minimal':
        data.extend(b'SYA:BEACON ArkOS/1')
    return bytes(data)


class Downloads(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.server = Path(folder.name)
        for board in catalog.BOARDS:
            for edition in catalog.editions(board):
                data = synthetic(board, edition)
                (cls.server/catalog.filename(board, edition)).write_bytes(data)
                (cls.server/catalog.filename(board, edition, True)).write_bytes(data[0x10000:])
        (cls.server/catalog.STUDIO).write_bytes(b'PK'+bytes(1000000))
        (cls.server/catalog.SYA).write_bytes(b'MZ'+bytes(1000000))
        (cls.server/'catalog.json').write_bytes(catalog.create(cls.server))

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.library = Library(self.folder, Mock())

    def response(self, url, **kwargs):
        self.assertTrue(url.startswith(catalog.BASE))
        name, _, query = url.removeprefix(catalog.BASE).partition('?')
        data = (self.server/name).read_bytes()
        if name != 'catalog.json':
            self.assertEqual(query, 'sha256='+sha256(data).hexdigest())
        response = BytesIO(data)
        response.url, response.status = url, 200
        return response

    def test_download_cache_repair_offline_and_optional_tools(self):
        with patch('downloads.urlopen', side_effect=self.response) as request:
            self.library.sync()
            self.assertEqual(len(list(self.folder.glob('*.bin'))), 40)
            self.assertEqual(request.call_count, 41)
            self.assertFalse(any((self.folder/name).exists() for name in catalog.TOOLS))
            self.library.sync()
            self.assertEqual(request.call_count, 42)
            path = self.folder/catalog.IMAGES[0]
            path.write_bytes(b'X'+path.read_bytes()[1:])
            with self.assertRaises(ValueError):
                self.library.image('ili9341', 'Installer')
            self.library.sync()
            self.assertEqual(request.call_count, 44)
            for name in catalog.TOOLS:
                self.library.tool(name, self.folder/name)
                self.assertEqual((self.folder/name).read_bytes(), (self.server/name).read_bytes())
        with patch('downloads.urlopen', side_effect=OSError('offline')):
            self.assertIn('без сети', self.library.sync())

    def test_reject_bad_catalog(self):
        source = json.loads((self.server/'catalog.json').read_bytes())
        with self.assertRaises(ValueError):
            catalog.parse(json.dumps(dict(source, version='0.4.0')))
        files = source['files']
        files['../untrusted.exe'] = files.pop(catalog.SYA)
        with self.assertRaises(ValueError):
            catalog.parse(json.dumps(source))
        files[catalog.SYA] = files.pop('../untrusted.exe')
        files[catalog.SYA]['bytes'] = -1
        with self.assertRaises(ValueError):
            catalog.parse(json.dumps(source))

    def test_corrupt_transfer_preserves_destination(self):
        self.library.files = catalog.parse((self.server/'catalog.json').read_bytes())
        path = self.folder/catalog.SYA
        path.write_bytes(b'previous')
        with patch('downloads.get', return_value=b'wrong'):
            with self.assertRaises(ValueError):
                self.library.tool(catalog.SYA, path)
        self.assertEqual(path.read_bytes(), b'previous')
        with patch('downloads.urlopen', side_effect=self.response):
            with self.assertRaises(ValueError):
                get(catalog.BASE+'catalog.json', 100, lambda n: None)

    def test_physical_profile_checks(self):
        data = synthetic('sticks3', 'Installer')
        files = catalog.parse((self.server/'catalog.json').read_bytes())
        with self.assertRaises(ValueError):
            catalog.filename('sticks3', 'Aurora')
        for app in (True, False):
            files[catalog.filename('stickc-plus2', 'Installer', app)] = files[catalog.filename('sticks3', 'Installer', app)]
        with self.assertRaisesRegex(ValueError, 'ESP header'):
            catalog.check_image(data, 'stickc-plus2', 'Installer', files)


class Flash(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.library = Mock()
        self.library.image.return_value = synthetic('ili9341', 'Installer')
        esp = patch('flash.esptool')
        self.esp = esp.start()
        self.addCleanup(esp.stop)
        self.rom = self.esp.detect_chip.return_value.__enter__.return_value
        self.rom.CHIP_NAME = 'ESP32'
        self.rom.secure_download_mode = False
        self.rom.get_secure_boot_enabled.return_value = False
        self.rom.get_flash_encryption_enabled.return_value = False
        self.esp.detect_flash_size.return_value = '4MB'
        self.esp.read_flash.return_value = b'x'*(4 << 20)

    def flash(self):
        return install(self.library, 'ili9341', 'Installer', 'COM3', 460800, self.folder)

    def test_write_only_full_after_backup(self):
        def on_write(*args):
            path, = self.folder.glob('*.bin')
            self.assertEqual(path.read_bytes(), self.esp.read_flash.return_value)
        self.esp.write_flash.side_effect = on_write
        _, saved = self.flash()
        self.assertTrue(saved.is_file())
        stub = self.esp.run_stub.return_value
        self.assertEqual(stub.WRITE_FLASH_ATTEMPTS, 1)
        payload = [(0, self.library.image.return_value)]
        self.esp.write_flash.assert_called_once_with(stub, payload)
        self.esp.verify_flash.assert_called_once_with(stub, payload)
        self.esp.reset_chip.assert_called_once_with(stub)
        self.esp.detect_chip.return_value.__exit__.assert_called_once()

    def test_mismatch_or_protection_blocks_flash(self):
        self.rom.CHIP_NAME = 'ESP32-S3'
        with self.assertRaises(ValueError): self.flash()
        self.rom.CHIP_NAME = 'ESP32'
        self.rom.get_secure_boot_enabled.return_value = True
        with self.assertRaises(ValueError): self.flash()
        self.rom.get_secure_boot_enabled.return_value = False
        self.rom.get_flash_encryption_enabled.return_value = True
        with self.assertRaises(ValueError): self.flash()
        self.rom.get_flash_encryption_enabled.return_value = False
        for size in ['8MB', None]:
            self.esp.detect_flash_size.return_value = size
            with self.assertRaises(ValueError): self.flash()
        self.esp.read_flash.assert_not_called()
        self.esp.write_flash.assert_not_called()

    def test_backup_or_verify_failure(self):
        with patch('flash.backup', side_effect=OSError('disk full')):
            with self.assertRaises(OSError): self.flash()
        self.esp.write_flash.assert_not_called()
        self.esp.verify_flash.side_effect = IOError('verify failed')
        with self.assertRaises(IOError): self.flash()
        self.esp.reset_chip.assert_not_called()


class Interface(unittest.TestCase):
    @patch('installer.list_ports.comports', return_value=[Mock(device='COM3', description='USB')])
    @patch('installer.messagebox.askyesno', return_value=False)
    def test_selection_and_cancel(self, ask, ports):
        root = tk.Tk()
        self.addCleanup(root.destroy)
        root.withdraw()
        app = Window(root, Path('.'))
        app.board.current(6)
        app.board.event_generate('<<ComboboxSelected>>')
        self.assertEqual(len(app.edition['values']), 2)
        self.assertEqual(app.port.current(), -1)
        app.port.current(0)
        app.controls()
        self.assertEqual(app.write['state'], 'disabled')
        app.ready = True
        app.controls()
        with patch.object(app, 'run') as run:
            app.write.invoke()
            ask.assert_called_once()
            run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
