"""Shared allowlist and file checks for Pages and native clients."""
from hashlib import sha256
import json
from pathlib import Path
import re
import sys


HERE = Path(__file__).resolve().parent
if not getattr(sys, 'frozen', False):
    sys.path.insert(0, str(HERE.parent/'tools'))
from ark_locale import tr
METADATA = HERE/'library.json' if getattr(sys, 'frozen', False) else HERE.parent/'lib/ArkOS/library.json'
VERSION = json.loads(METADATA.read_text('utf8'))['version']
DIRECTORY = f'downloads/{VERSION}/'
BASE = 'https://urlsafe.github.io/ArkOS/' + DIRECTORY
STUDIO = 'CYD-Studio-win64.zip'
SYA = 'SYA-Setup-win64.exe'
TOOLS = (STUDIO, SYA)
UNIX_STUDIO = {'linux':'CYD-Studio-linux.tar.gz', 'darwin':'CYD-Studio-macos.tar.gz'}
UNIX = tuple(UNIX_STUDIO.values()) + ('BinInstaller-linux', 'BinInstaller-macos')
BOARDS = {
    'ili9341': ('CYD · ILI9341', 'ESP32', 4),
    'st7789': ('CYD · ST7789', 'ESP32', 4),
    'e32r28t-ili9341': ('E32R28T · ILI9341', 'ESP32', 4),
    'e32r28t-st7789': ('E32R28T · ST7789', 'ESP32', 4),
    's3-16mb-ili9341': ('ESP32-S3 · external SPI ILI9341', 'ESP32-S3', 16),
    'stickc-plus2': ('M5StickC Plus2 · K016-P2', 'ESP32', 8),
    'sticks3': ('M5StickS3 · K150', 'ESP32-S3', 8),
}
EXPERIMENTAL = {
    'stickc-plus2-sd': ('M5StickC Plus2 · microSD (HAT + Grove)', 'ESP32', 8),
    'cardputer': ('M5Stack Cardputer (original)', 'ESP32-S3', 8),
    'stickc-plus': ('M5StickC Plus', 'ESP32', 4),
    't-embed': ('LilyGO T-Embed (original)', 'ESP32-S3', 16),
    'waveshare-s3-lcd-147': ('Waveshare ESP32-S3-LCD-1.47', 'ESP32-S3', 16),
    'buttons-esp32': ('ESP32 · ST7789 135×240 + A/B', 'ESP32', 4),
    'buttons-s3': ('ESP32-S3 · ST7789 135×240 + A/B', 'ESP32-S3', 8),
}
BOARDS.update(EXPERIMENTAL)


def editions(board):
    if board in EXPERIMENTAL: return ['Installer']
    choices = ['Installer', 'MA']
    if not board.startswith('stick'):
        choices.insert(1, 'Aurora')
    if board == 'ili9341':
        choices.append('Minimal')
    return choices


def filename(board, edition, app=False):
    if board not in BOARDS or edition not in editions(board):
        raise ValueError(tr('Unsupported ArkOS profile', 'Неизвестный профиль ArkOS'))
    return f'ArkOS-{edition}-{board}' + ('-app.bin' if app else '.bin')


IMAGES = tuple(filename(b, e, app) for b in BOARDS for e in editions(b) for app in (False, True))


def parse(raw):
    manifest = json.loads(raw)
    if not isinstance(manifest, dict) or manifest.get('version') != VERSION:
        raise ValueError(tr(f'Expected ArkOS {VERSION}', f'Требуется ArkOS {VERSION}'))
    files = manifest.get('files')
    if not isinstance(files, dict) or set(files)-set(UNIX) != set(IMAGES + TOOLS):
        raise ValueError(tr('Unexpected file list in catalog.json', 'Неверный список файлов в catalog.json'))
    for name, item in files.items():
        limit = (200 if name==STUDIO else 64 if name in UNIX or name==SYA else 8) << 20
        if (not isinstance(item, dict) or type(item.get('bytes')) is not int or
                not 1000000 <= item['bytes'] <= limit or
                not isinstance(item.get('sha256'), str) or not re.fullmatch('[a-f0-9]{64}', item['sha256'])):
            raise ValueError(tr(f'Invalid metadata: {name}', f'Неверные метаданные: {name}'))
    return files


def matches(data, item):
    return len(data) == item['bytes'] and sha256(data).hexdigest() == item['sha256']


def check_image(data, board, edition, files):
    """Check both hashes and hardware headers against the selected profile."""
    full, app = filename(board, edition), filename(board, edition, True)
    _, chip, mb = BOARDS[board]
    if not matches(data, files[full]) or not matches(data[0x10000:], files[app]):
        raise ValueError(f'SHA-256: {full} / {app}')
    for pos in (0 if chip == 'ESP32-S3' else 4096, 0x10000):
        if (data[pos] != 0xe9 or 1 << (data[pos+3] >> 4) != mb or
                int.from_bytes(data[pos+12:pos+14], 'little') != (9 if chip == 'ESP32-S3' else 0)):
            raise ValueError(tr(f'Incompatible ESP header: {full}', f'Несовместимый заголовок ESP: {full}'))
    if (data[0x8000:0x8002] != b'\xaa\x50' or VERSION.encode()+b'\0' not in data[0x10000:] or
            f'ArkOS-board:{board};'.encode() not in data[0x10000:0x50000] or
            (b'ArkOS-Installer' in data) != (edition == 'Installer') or
            (b'SYA:BEACON ArkOS/1' in data) != (edition != 'Minimal') or
            (mb > 4 and f'ArkOS-target:{board};'.encode() not in data)):
        raise ValueError(tr(f'Unexpected ArkOS image: {full}', f'Неверный образ ArkOS: {full}'))


def create(folder):
    files = {}
    for name in IMAGES + TOOLS + tuple(n for n in UNIX if (folder/n).is_file()):
        data = (folder/name).read_bytes()
        if name in UNIX:
            magic = b'\x1f\x8b' if name.endswith('.gz') else b'\x7fELF' if name.endswith('linux') else b'\xcf\xfa\xed\xfe'
            if not data.startswith(magic): raise ValueError(f'Invalid native download: {name}')
        if name in TOOLS and data[:2] != (b'PK' if name == STUDIO else b'MZ'):
            raise ValueError(tr(f'Invalid Windows download: {name}', f'Повреждён файл Windows: {name}'))
        files[name] = {'bytes': len(data), 'sha256': sha256(data).hexdigest()}
    raw = json.dumps({'version': VERSION, 'files': files}, sort_keys=True, indent=2).encode('ascii')
    parse(raw)
    for board in BOARDS:
        for edition in editions(board):
            check_image((folder/filename(board, edition)).read_bytes(), board, edition, files)
    return raw
