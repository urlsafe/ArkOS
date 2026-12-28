"""One serial session for identification, complete backup, write and verification."""
from datetime import datetime
import os
from pathlib import Path
import re
from tempfile import NamedTemporaryFile

import esptool
from esptool.logger import EspLog, EsptoolLogger

from catalog import BOARDS


class Progress(EsptoolLogger):
    def phase(self, text):
        self.text = text
        self.report(text, 0)

    def progress_bar(self, cur_iter, total_iters, **kwargs):
        if total_iters:
            self.report(self.text, 100*cur_iter/total_iters)


def backup(data, directory, port):
    directory.mkdir(parents=True, exist_ok=True)
    prefix = datetime.now().strftime('%Y-%m-%d_%H-%M-%S_') + port + '_'
    out = NamedTemporaryFile(dir=directory, prefix=prefix, suffix='.part', delete=False)
    path = Path(out.name)
    try:
        with out:
            out.write(data)
            out.flush()
            os.fsync(out.fileno())
        if path.read_bytes() != data:
            raise IOError('Не удалось проверить резервную копию.')
        return path.rename(path.with_suffix('.bin'))
    finally:
        path.unlink(missing_ok=True)


def install(library, board, edition, port, baud, backups):
    if not re.fullmatch('COM[1-9][0-9]*', port) or baud not in (115200, 460800):
        raise ValueError('Проверьте порт и скорость.')
    # Hold the exact bytes we verified; never reopen the path during flashing.
    image = library.image(board, edition)
    _, chip, mb = BOARDS[board]
    previous = EspLog()
    log = Progress()
    log.report = library.progress
    EspLog.set_logger(log)
    try:
        log.phase(f'{port}  ·  Проверка устройства…')
        with esptool.detect_chip(port=port) as rom:
            if rom.CHIP_NAME != chip:
                raise ValueError(f'Обнаружен {rom.CHIP_NAME}, выбран {chip}.')
            if rom.secure_download_mode or rom.get_secure_boot_enabled() or rom.get_flash_encryption_enabled():
                raise ValueError('Устройство защищено. Используйте штатный способ обновления производителя.')
            esp = esptool.run_stub(rom)
            esptool.attach_flash(esp)
            size = esptool.detect_flash_size(esp)
            if size != f'{mb}MB':
                raise ValueError(f'Обнаружено: {size or "неизвестно"}. Требуется {mb} МБ.')
            if baud != 115200:
                esp.change_baud(baud)
            log.phase(f'{port}  ·  Резервная копия  ·  {mb} МБ')
            data = esptool.read_flash(esp, 0, mb << 20, flash_size=size)
            if not data or len(data) != mb << 20:
                raise IOError('Неполная резервная копия. Запись отменена.')
            saved = backup(data, backups, port)
            log.phase(f'{port}  ·  Запись ArkOS  ·  Не отключайте USB')
            # A re-opened COM port could belong to a different device.
            esp.WRITE_FLASH_ATTEMPTS = 1
            esptool.write_flash(esp, [(0, image)])
            log.phase(f'{port}  ·  Проверка записи…')
            esptool.verify_flash(esp, [(0, image)])
            esptool.reset_chip(esp)
        return f'ArkOS записана и проверена  ·  {port}', saved
    finally:
        EspLog.set_logger(previous)
