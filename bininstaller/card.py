"""Copy only ArkOS records on media selected by the user, without following links."""
from hashlib import sha256
import json
from pathlib import Path
import re
from tempfile import TemporaryDirectory, mkdtemp
from datetime import datetime

from ark_locale import tr


def snapshot(source, target):
    hashes = {}
    def walk(folder, depth):
        if folder.is_symlink() or folder.is_junction() or not folder.is_dir():
            raise ValueError(tr('Invalid ArkOS directory', 'Неверная папка ArkOS')+': '+str(folder))
        for entry in folder.iterdir():
            pattern = (r'[0-9a-f]{16}', r'arkapps|arkdesk|arkui|network',
                       r'[a-z0-9_]{1,15}\.bin(?:\.(?:tmp|bak))?')[depth]
            if not re.fullmatch(pattern, entry.name, re.ASCII | re.I) or entry.is_symlink() or entry.is_junction():
                raise ValueError(tr('Unexpected entry: ', 'Неизвестная запись: ')+str(entry))
            if depth < 2:
                walk(entry, depth+1)
                continue
            if not entry.is_file() or entry.stat().st_size > 16416 or len(hashes)>=4096:
                raise ValueError(tr('Invalid record: ', 'Неверная запись: ')+str(entry))
            rel = entry.relative_to(source)
            dst = target/rel
            dst.parent.mkdir(parents=True, mode=0o700, exist_ok=True)
            data = entry.read_bytes()
            with dst.open('xb') as output:
                output.write(data)
            if dst.read_bytes()!=data:
                raise IOError(tr('Verification failed: ', 'Ошибка проверки: ')+str(dst))
            hashes[rel.as_posix()] = sha256(data).hexdigest()
    walk(source, 0)
    if not hashes:
        raise ValueError(tr('No ArkOS records found.', 'Записи ArkOS не найдены.'))
    return hashes


def backup_card(root: Path, backups: Path):
    backups.mkdir(mode=0o700, parents=True, exist_ok=True)
    if (backups.resolve().is_relative_to((root/'ArkOS').resolve()) or
            root.resolve().is_relative_to(backups.resolve())):
        raise ValueError(tr('Choose the card root.', 'Выберите корень карты.'))
    out = Path(mkdtemp(prefix=datetime.now().strftime('microSD_%Y%m%d_%H%M%S_'), dir=backups))
    hashes = snapshot(root/'ArkOS', out/'ArkOS')
    (out/'microSD.json').write_text(json.dumps(hashes, sort_keys=True, indent=2), encoding='ascii')
    return tr('Card files copied and verified.', 'Файлы карты скопированы и проверены.'), out


def restore_card(manifest: Path, root: Path):
    if manifest.name!='microSD.json' or manifest.stat().st_size > 1024*1024:
        raise ValueError(tr('Select microSD.json.', 'Выберите microSD.json.'))
    expected = json.loads(manifest.read_text('ascii'))
    target = root/'ArkOS'
    if target.exists() or target.is_symlink() or target.is_junction():
        raise FileExistsError(tr('Keep your existing ArkOS folder. Restore to a blank card.',
                                 'Сохраните имеющуюся папку ArkOS. Используйте чистую карту.'))
    with TemporaryDirectory(dir=root) as staging:
        folder = Path(staging)/'ArkOS'
        if snapshot(manifest.parent/'ArkOS', folder)!=expected:
            raise ValueError(tr('Card checksum mismatch.', 'Не совпала контрольная сумма файлов карты.'))
        folder.rename(target)
    return tr('Card files restored and verified.', 'Файлы карты восстановлены и проверены.'), target
