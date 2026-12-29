"""CYD Studio — one isolated ESP32 per worker. SPDX-License-Identifier: GPL-2.0-or-later"""
import hashlib
import os
from pathlib import Path
import sys

if not (Path(__file__).parent/'python312._pth').is_file():
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from ark_locale import tr

from cydemu.boards import get_board
from cydemu.flashimg import FlashChip, FlashError, classify
from cydemu.machine import Machine, QEMU_LIB


BOARDS = {
    'ESP32-2432S028R   /   ILI9341': 'esp32-2432s028r',
    'ESP32-2432S028R   /   ST7789': 'esp32-2432s028r-st7789',
    'E32R28T   /   ILI9341': 'e32r28t',
    'E32R28T   /   ST7789': 'e32r28t-st7789',
    'CYD 320x240  /  EasyWave · UI': 'wave',
    'M5StickC Plus2  /  EasyWave · UI': 'stick-wave',
    'M5StickC Plus2  /  MA · UI': 'stickc-plus2',
    'M5StickS3  /  MA · UI': 'sticks3',
    tr('ESP32-S3 16 MB  /  MA · UI', 'ESP32-S3 16 МБ  /  MA · UI'): 's3-16mb',
}
HERE = Path(__file__).resolve().parent
PORTABLE = (HERE/'python312._pth').is_file()
BASE = HERE.parent if PORTABLE else HERE
IMAGES = BASE / 'firmware' if (BASE / 'firmware').is_dir() else BASE.parent / 'dist'
state_home = Path(os.environ.get('XDG_DATA_HOME') or Path.home()/'.local/share')
if sys.platform=='darwin': state_home=Path.home()/'Library/Application Support'
if os.name=='nt': state_home=Path(os.environ['LOCALAPPDATA'])
STATE = state_home / 'ArkOS' / 'CYD Studio'
if os.name!='nt': BOARDS['CYD 320x240  /  MA · UI']='cyd-ui'


def bundled(board, desktop='Aurora'):
    variant = 'e32r28t-' if board.startswith('e32r28t') else ''
    panel = 'st7789' if board.endswith('st7789') else 'ili9341'
    return IMAGES / f'ArkOS-{desktop}-{variant}{panel}.bin'


def profile(path, fallback):
    name = path.stem.lower()
    if not name.startswith('arkos-'):
        return fallback
    return ('e32r28t' if 'e32r28t' in name else 'esp32-2432s028r') + ('-st7789' if 'st7789' in name else '')


def storage(image, board, root):
    if image.stem.lower().startswith('arkos-') and any(tag in image.stem.lower() for tag in ('-stick', '-s3-')):
        raise FlashError(tr('Use a CYD image. M5Stick and ESP32-S3 profiles require different hardware.', 'Нужен образ CYD. Профили M5Stick и ESP32-S3 требуют другой платы.'))
    if not image.is_file() or image.stat().st_size > board['flash_size']:
        raise FlashError(tr('Choose an ESP32 image up to 4 MB.', 'Выберите образ ESP32 размером до 4 МБ.'))
    blob = image.read_bytes()
    kind = classify(blob)
    if kind not in ('app', 'merged'):
        raise FlashError(tr('Choose a full ESP32 image or an application .bin.', 'Нужен полный образ ESP32 или приложение .bin.'))
    header = 4096 if kind == 'merged' else 0
    if blob[header + 12:header + 14] != b'\0\0':
        raise FlashError(tr('Only classic ESP32 (WROOM-32) is supported.', 'Поддерживается классический ESP32 (WROOM-32).'))
    if blob[header+3] >> 4 in (3, 4, 5, 6, 7):
        raise FlashError(tr('The flash size in the header exceeds the 4 MB on this board.', 'Размер flash в заголовке превышает 4 МБ этой платы.'))
    digest = hashlib.sha256(blob).hexdigest()[:24]
    folder = root / board['name'] / digest
    folder.mkdir(parents=True, exist_ok=True)
    return FlashChip(folder, board['flash_size'])


class Pointer:
    """Keep the actual click length in virtual time when TCG is slower than the host.

    The instantaneous mode deliberately does no compensation. Both modes feed
    the same XPT2046 peripheral, never the guest UI or the guest event loop.
    """
    def __init__(self, machine):
        self.device = machine
        self.last_host = None
        self.due = 0
        self.down = False

    def change(self, phase, point, stamp, timed):
        now = self.device.virtual_ms()
        if phase == 'down' and (self.down or self.device.events_pending() >= 400):
            return
        if phase != 'down' and not self.down:
            return
        if phase == 'move' and self.device.events_pending() >= 400:
            return  # reserve capacity for release
        # Tk's native millisecond counter wraps after about 49 days on Windows.
        gap = (stamp - self.last_host) & 0xffffffff if self.last_host is not None else 0
        if gap > 60000:
            gap = 60000 if self.down else 0
        # A long pause on the PC can still be shorter than one ongoing
        # touch in the VM. Leave a real release gap even when catching up.
        interval = gap if self.down or (self.last_host is not None and gap <= 250) else 20
        if not self.due:
            interval = 1
        self.due = max(now, self.due + (max(1, interval) if timed else 1))
        self.down = phase != 'up'
        self.device.touch_event(self.due - now, self.down, *point)
        self.last_host = stamp

    def click(self, x, y):
        if self.down or self.device.events_pending() >= 400:
            return
        now = self.device.virtual_ms()
        start = max(now, self.due + 20)
        self.device.touch_event(start - now, True, x, y)
        self.device.touch_event(start - now + 28, False)
        self.due = start + 28
        self.last_host = None


def run(conn, image, board_name, root, wifi=False):
    """QEMU owns process-wide state. Keep the GUI alive across a cold boot."""
    try:
        board = get_board(board_name)
        chip = storage(image, board, root)
        with (chip.dir / 'board.lock').open('a+b') as lock:
            try:
                if os.name=='nt':
                    import msvcrt
                    lock.seek(0)
                    msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
                else:
                    import fcntl
                    fcntl.flock(lock.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
            except OSError as exc:
                raise RuntimeError(tr('This image is already running on the same virtual board.', 'Этот образ уже запущен на такой же виртуальной плате.')) from exc
            if not chip.exists() or not (chip.dir / 'ready').exists():
                chip.flash(image, erase=True)
                (chip.dir / 'ready').touch()
            from cydemu.flashimg import OFFLINE_MAC, DEFAULT_MAC
            chip.ensure_efuse(DEFAULT_MAC if wifi else OFFLINE_MAC)
            device = Machine(board, chip.path, chip.efuse_path, icount_shift=3, wifi=wifi,
                             extra_args=['-accel', 'tcg,tb-size=32'])
            conn.send(('ready', str(chip.dir)))
            service(conn, device)
    except (EOFError, BrokenPipeError):
        pass
    except Exception as exc:
        conn.send(('error', f'{type(exc).__name__}: {exc}'))
    finally:
        conn.close()
        # libqemu runs non-returning native threads, so don't unload it first.
        os._exit(0)


def service(conn, device):
    pointer = Pointer(device)
    frame_key = None
    while True:
        op, *args = conn.recv()
        if op == 'exit':
            return
        if op == 'read':
            s = device.status()
            if s['exited']:
                raise RuntimeError(tr('QEMU exited.', 'QEMU завершил работу.'))
            d = s['display']
            key = (d['draw_seq'], d['pixels_written'], s['backlight']['brightness'])
            frame = device.frame(backlight='scale') if key != frame_key else None
            frame_key = key
            serial = device.uart_read()
            conn.send(('update', s, frame, serial[-32768:]))
        elif op == 'pointer':
            pointer.change(*args)
        elif op == 'click':
            pointer.click(*args)
        elif op == 'sensor':
            noise, z1, z2, x0, x1, y0, y1 = args
            device.set_noise(noise)
            t = device.board['touch']
            t.update(z1=z1, z2=z2)
            t['ch90'].update(at0=x0, at_max=x1)
            t['chD0'].update(at0=y1, at_max=y0)
        elif op == 'adc':
            device.set_adc_mv(34, args[0])
        elif op == 'reset':
            device.pin_event(0, 0, 1)
            device.touch_event(0, False)
            device.reset()
            pointer = Pointer(device)
        elif op == 'boot':
            device.pin_event(0, device.pins['boot'], 0)
            device.pin_event(140, device.pins['boot'], 1)
        elif op == 'uart':
            device.uart_write(args[0])
        elif op == 'series':
            # Exact device-time test, independent of the PC's UI frame rate.
            points, hold, period = args
            if device.events_pending() or pointer.down:
                conn.send(('notice', tr('Wait for the previous touch to finish.', 'Дождитесь завершения предыдущего касания.')))
                continue
            device.touch_series(points, hold, period)
            pointer.due = device.virtual_ms() + len(points) * period
