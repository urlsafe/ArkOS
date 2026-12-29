"""One serial session for identification, complete backup, write and verification."""
from datetime import datetime
from hashlib import sha256
import json
import struct
import os
from pathlib import Path
import re
from tempfile import NamedTemporaryFile

import esptool
from esptool.logger import EspLog, EsptoolLogger

from catalog import BOARDS
from ark_locale import tr


class Progress(EsptoolLogger):
    def phase(self, text):
        self.text = text
        self.report(text, 0)

    def progress_bar(self, cur_iter, total_iters, **kwargs):
        if total_iters:
            self.report(self.text, 100*cur_iter/total_iters)


def backup(data, directory, port, identity):
    directory.mkdir(mode=0o700, parents=True, exist_ok=True)
    prefix = datetime.now().strftime('%Y-%m-%d_%H-%M-%S_') + Path(port).name + '_'
    out = NamedTemporaryFile(dir=directory, prefix=prefix, suffix='.part', delete=False)
    path = Path(out.name)
    try:
        with out:
            out.write(data)
            out.flush()
            os.fsync(out.fileno())
        if path.read_bytes() != data:
            raise IOError(tr('Could not verify the backup.', 'Не удалось проверить резервную копию.'))
        saved = path.rename(path.with_suffix('.bin'))
        # Keep the exact full dump even for non-ArkOS layouts. Export known data
        # partitions as separate files, never use an on-device label as a path.
        parts = saved.with_suffix('.files')
        parts.mkdir(mode=0o700)
        for pos in range(0x8000, 0x8c00, 32):
            magic, kind, sub, offset, length, label = struct.unpack_from('<HBBII16s', data, pos)
            if magic != 0x50aa:
                break
            key = label.split(b'\0')[0]
            if kind != 1 or key not in (b'nvs', b'desks', b'spiffs', b'littlefs', b'fatfs'):
                continue
            if offset < 0x9000 or length < 4096 or offset + length > len(data):
                continue
            with (parts/(key.decode()+'.bin')).open('xb') as part:
                part.write(data[offset:offset+length])
        meta = dict(identity, sha256=sha256(data).hexdigest(), schema=1)
        with saved.with_suffix('.json').open('x', encoding='ascii') as f:
            json.dump(meta, f, sort_keys=True)
            f.flush()
            os.fsync(f.fileno())
        return saved
    finally:
        path.unlink(missing_ok=True)


def check_port(port, baud):
    if not re.fullmatch(r'COM[1-9][0-9]*|/dev/(?:tty(?:USB|ACM|AMA)\d+|(?:cu|tty)\.[a-zA-Z0-9._-]+)', port) or baud not in (115200, 460800):
        raise ValueError(tr('Check the port and baud rate.', 'Проверьте порт и скорость.'))


def check_protection(rom):
    if rom.secure_download_mode or rom.get_secure_boot_enabled() or rom.get_flash_encryption_enabled():
        raise ValueError(tr("Protected device. Use the manufacturer's update method.", 'Устройство защищено. Используйте штатный способ обновления производителя.'))


def detect(port):
    check_port(port, 115200)
    with esptool.detect_chip(port=port) as rom:
        check_protection(rom)
        esp = esptool.run_stub(rom)
        try:
            esptool.attach_flash(esp)
            size = esptool.detect_flash_size(esp)
            candidates = [b for b, (_, chip, mb) in BOARDS.items() if chip == rom.CHIP_NAME and size == f'{mb}MB']
            # A previous ArkOS installation can identify the exact build. A
            # USB-UART bridge alone cannot tell us the panel or the wiring.
            marker = b''
            if candidates:
                marker = esptool.read_flash(esp, 0x10000, 0x40000, flash_size=size)
            matches = [b for b in candidates if f'ArkOS-board:{b};'.encode() in marker]
            return rom.CHIP_NAME, size, candidates, matches[0] if len(matches)==1 else None
        finally:
            esptool.reset_chip(esp)


def read_backup(path):
    if path.suffix != '.bin' or path.stat().st_size not in (4<<20, 8<<20, 16<<20):
        raise ValueError(tr('Choose a full BinInstaller backup.', 'Выберите полную копию BinInstaller.'))
    meta = json.loads(path.with_suffix('.json').read_text('ascii'))
    data = path.read_bytes()
    if (meta.get('schema') != 1 or meta.get('board') not in BOARDS or
            len(data) != BOARDS[meta['board']][2]<<20 or sha256(data).hexdigest() != meta.get('sha256')):
        raise ValueError(tr('Backup verification failed.', 'Копия не прошла проверку.'))
    return meta, data


def restore(library, path, port, baud, backups):
    meta, data = read_backup(path)
    return write(library, meta['board'], data, port, baud, backups, meta)


def install(library, board, edition, port, baud, backups):
    # Hold the exact bytes we verified; never reopen the path during flashing.
    image = library.image(board, edition)
    return write(library, board, image, port, baud, backups)


def segments(board, image, previous):
    # Skip the device key partition completely on compatible reinstalls. The
    # application and boot data still come verbatim from the checked image.
    nvs = struct.pack('<HBBII16s', 0x50aa, 1, 2, 0x9000, 0x5000, b'nvs')
    marker = f'ArkOS-board:{board};'.encode()
    if (image[0x8000:0x801c] == nvs and image[0x8000:0x9000] == previous[0x8000:0x9000]
            and image[0x9000:0xe000] == b'\xff'*0x5000
            and marker in previous[0x10000:0x50000] and marker in image[0x10000:0x50000]):
        return [(0, image[:0x9000]), (0xe000, image[0xe000:])]
    return [(0, image)]


def write(library, board, image, port, baud, backups, restore_meta=None):
    check_port(port, baud)
    _, chip, mb = BOARDS[board]
    previous = EspLog()
    log = Progress()
    log.report = library.progress
    EspLog.set_logger(log)
    try:
        log.phase(tr(f'{port}  ·  Checking device…', f'{port}  ·  Проверка устройства…'))
        with esptool.detect_chip(port=port) as rom:
            if rom.CHIP_NAME != chip:
                raise ValueError(tr(f'Detected {rom.CHIP_NAME}, selected {chip}.', f'Обнаружен {rom.CHIP_NAME}, выбран {chip}.'))
            check_protection(rom)
            mac = bytes(rom.read_mac())
            if len(mac)!=6 or mac in (bytes(6), b'\xff'*6):
                raise ValueError(tr('Cannot identify device.', 'Не удалось определить устройство.'))
            identity = dict(mac=mac.hex(), chip=chip, board=board)
            if restore_meta and any(restore_meta.get(k)!=v for k,v in identity.items()):
                raise ValueError(tr('Backup belongs to another device.', 'Копия сделана на другом устройстве.'))
            esp = esptool.run_stub(rom)
            esptool.attach_flash(esp)
            size = esptool.detect_flash_size(esp)
            if size != f'{mb}MB':
                raise ValueError(tr(f'Detected: {size or "unknown"}. Required: {mb} MB.', f'Обнаружено: {size or "неизвестно"}. Требуется {mb} МБ.'))
            if baud != 115200:
                esp.change_baud(baud)
            log.phase(tr(f'{port}  ·  Backing up  ·  {mb} MB', f'{port}  ·  Резервная копия  ·  {mb} МБ'))
            data = esptool.read_flash(esp, 0, mb << 20, flash_size=size)
            if not data or len(data) != mb << 20:
                raise IOError(tr('Incomplete backup. Flashing cancelled.', 'Неполная резервная копия. Запись отменена.'))
            saved = backup(data, backups, port, identity)
            log.phase(tr(f'{port}  ·  Writing flash  ·  Keep USB connected', f'{port}  ·  Запись flash  ·  Не отключайте USB'))
            # A re-opened COM port could belong to a different device.
            esp.WRITE_FLASH_ATTEMPTS = 1
            blocks = [(0, image)] if restore_meta else segments(board, image, data)
            esptool.write_flash(esp, blocks)
            log.phase(tr(f'{port}  ·  Verifying flash…', f'{port}  ·  Проверка записи…'))
            esptool.verify_flash(esp, blocks)
            if len(blocks)==2 and esptool.read_flash(esp, 0x9000, 0x5000, flash_size=size) != data[0x9000:0xe000]:
                raise IOError(tr('Device settings could not be verified.', 'Не удалось проверить настройки устройства.'))
            if restore_meta and esptool.read_flash(esp, 0, len(image), flash_size=size) != image:
                raise IOError(tr('Full readback differs.', 'Содержимое flash отличается от копии.'))
            esptool.reset_chip(esp)
        if restore_meta:
            return tr('Backup restored and verified.', 'Копия восстановлена и проверена.'), saved
        return tr(f'ArkOS written and verified  ·  {port}', f'ArkOS записана и проверена  ·  {port}'), saved
    finally:
        EspLog.set_logger(previous)
