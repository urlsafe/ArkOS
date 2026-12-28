"""Shared allowlist and file checks for the Pages publisher and Windows client."""
from hashlib import sha256
import json
from pathlib import Path
import re
import sys


HERE = Path(__file__).resolve().parent
METADATA = HERE/'library.json' if getattr(sys, 'frozen', False) else HERE.parent/'lib/ArkOS/library.json'
VERSION = json.loads(METADATA.read_text('utf8'))['version']
DIRECTORY = f'downloads/{VERSION}/'
BASE = 'https://urlsafe.github.io/ArkOS/' + DIRECTORY
STUDIO = 'CYD-Studio-win64.zip'
SYA = 'SYA-Setup-win64.exe'
TOOLS = (STUDIO, SYA)
BOARDS = {
    'ili9341': ('CYD · ILI9341', 'ESP32', 4),
    'st7789': ('CYD · ST7789', 'ESP32', 4),
    'e32r28t-ili9341': ('E32R28T · ILI9341', 'ESP32', 4),
    'e32r28t-st7789': ('E32R28T · ST7789', 'ESP32', 4),
    's3-16mb-ili9341': ('ESP32-S3 · external SPI ILI9341', 'ESP32-S3', 16),
    'stickc-plus2': ('M5StickC Plus2 · K016-P2', 'ESP32', 8),
    'sticks3': ('M5StickS3 · K150', 'ESP32-S3', 8),
}


def editions(board):
    choices = ['Installer', 'MA']
    if not board.startswith('stick'):
        choices.insert(1, 'Aurora')
    if board == 'ili9341':
        choices.append('Minimal')
    return choices


def filename(board, edition, app=False):
    if board not in BOARDS or edition not in editions(board):
        raise ValueError('Unsupported ArkOS profile')
    return f'ArkOS-{edition}-{board}' + ('-app.bin' if app else '.bin')


IMAGES = tuple(filename(b, e, app) for b in BOARDS for e in editions(b) for app in (False, True))


def parse(raw):
    manifest = json.loads(raw)
    if not isinstance(manifest, dict) or manifest.get('version') != VERSION:
        raise ValueError(f'Expected ArkOS {VERSION}')
    files = manifest.get('files')
    if not isinstance(files, dict) or set(files) != set(IMAGES + TOOLS):
        raise ValueError('Unexpected file list in catalog.json')
    for name, item in files.items():
        limit = {STUDIO: 200, SYA: 48}.get(name, 8) << 20
        if (not isinstance(item, dict) or type(item.get('bytes')) is not int or
                not 1000000 <= item['bytes'] <= limit or
                not isinstance(item.get('sha256'), str) or not re.fullmatch('[a-f0-9]{64}', item['sha256'])):
            raise ValueError(f'Invalid metadata: {name}')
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
            raise ValueError(f'Incompatible ESP header: {full}')
    if (data[0x8000:0x8002] != b'\xaa\x50' or VERSION.encode()+b'\0' not in data[0x10000:] or
            (b'ArkOS-Installer' in data) != (edition == 'Installer') or
            (b'SYA:BEACON ArkOS/1' in data) != (edition != 'Minimal') or
            (mb > 4 and f'ArkOS-target:{board};'.encode() not in data)):
        raise ValueError(f'Unexpected ArkOS image: {full}')


def create(folder):
    files = {}
    for name in IMAGES + TOOLS:
        data = (folder/name).read_bytes()
        if name in TOOLS and data[:2] != (b'PK' if name == STUDIO else b'MZ'):
            raise ValueError(f'Invalid Windows download: {name}')
        files[name] = {'bytes': len(data), 'sha256': sha256(data).hexdigest()}
    raw = json.dumps({'version': VERSION, 'files': files}, sort_keys=True, indent=2).encode('ascii')
    parse(raw)
    for board in BOARDS:
        for edition in editions(board):
            check_image((folder/filename(board, edition)).read_bytes(), board, edition, files)
    return raw
