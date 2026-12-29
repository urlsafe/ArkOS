"""Download only known assets from the matching ArkOS channel."""
from http.client import HTTPException
import os
from pathlib import Path
from tempfile import NamedTemporaryFile
from urllib.request import urlopen

import catalog
from ark_locale import tr


def save(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = NamedTemporaryFile(dir=path.parent, suffix='.part', delete=False)
    try:
        with temp:
            temp.write(data)
        os.replace(temp.name, path)
    finally:
        Path(temp.name).unlink(missing_ok=True)


def get(url, limit, progress):
    with urlopen(url, timeout=30) as response:
        if response.status != 200 or response.url != url:
            raise ValueError(tr('Unexpected response from GitHub Pages', 'Неожиданный ответ GitHub Pages'))
        data = bytearray()
        while chunk := response.read(128*1024):
            data.extend(chunk)
            if len(data) > limit:
                raise ValueError(tr('Download larger than expected', 'Размер файла превышает ожидаемый'))
            progress(len(data))
        return bytes(data)


class Library:
    def __init__(self, folder, progress, base=catalog.BASE):
        self.folder = folder
        self.progress = progress
        self.base = base
        self.files = {}

    def fetch(self, name, path, progress):
        if name not in (*catalog.IMAGES, *catalog.TOOLS, *catalog.UNIX_STUDIO.values()):
            raise ValueError(tr('Unknown file', 'Неизвестный файл'))
        item = self.files[name]
        if path.is_file() and path.stat().st_size == item['bytes'] and catalog.matches(path.read_bytes(), item):
            progress(item['bytes'])
            return
        url = self.base + name + '?sha256=' + item['sha256']
        data = get(url, item['bytes'], progress)
        if not catalog.matches(data, item):
            raise ValueError(f'SHA-256: {name}')
        save(path, data)

    def sync(self):
        index = self.folder/'catalog.json'
        offline = False
        self.progress(tr('Fetching the ArkOS catalog…', 'Получение каталога ArkOS…'), 0)
        try:
            raw = get(self.base+'catalog.json', 32768, lambda n: None)
        except (OSError, HTTPException):
            if not index.is_file():
                raise
            raw = index.read_bytes()
            offline = True
        self.files = catalog.parse(raw)
        total = sum(self.files[name]['bytes'] for name in catalog.IMAGES)
        done = 0
        for i, name in enumerate(catalog.IMAGES, 1):
            label = f'{i} / {len(catalog.IMAGES)}   ·   {name}'
            self.fetch(name, self.folder/name, lambda n: self.progress(label, (done+n)*100/total))
            done += self.files[name]['bytes']
        for board in catalog.BOARDS:
            for edition in catalog.editions(board):
                self.image(board, edition)
        if not offline:
            save(index, raw)
        return tr(f'{len(catalog.IMAGES)} files verified', f'{len(catalog.IMAGES)} файлов проверено') + (tr('  ·  offline', '  ·  без сети') if offline else '  ·  SHA-256')

    def image(self, board, edition):
        data = (self.folder/catalog.filename(board, edition)).read_bytes()
        catalog.check_image(data, board, edition, self.files)
        return data

    def tool(self, name, target):
        if name not in (*catalog.TOOLS,*catalog.UNIX_STUDIO.values()) or name not in self.files or target.suffix.lower() != Path(name).suffix:
            raise ValueError(tr('Keep the original file extension.', 'Сохраните файл с исходным расширением.'))
        self.fetch(name, target, lambda n: self.progress(name, n*100/self.files[name]['bytes']))
        return tr(f'{target.name}  ·  SHA-256 verified', f'{target.name}  ·  SHA-256 проверен')
