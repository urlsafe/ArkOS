"""Files supplied with the two ArkOS archives. Exclude generated and local state."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def project_sources():
    for name in ('.gitignore', '.gitattributes', 'platformio.ini', 'README.md', 'README.ru.md', 'LICENSE'):
        yield ROOT / name
    for folder in ('lib', 'src', 'include', 'tools', 'tests', 'docs', 'desktops', 'apps', 'sya', 'bininstaller', '.github'):
        for path in (ROOT / folder).rglob('*'):
            if path.is_file() and '__pycache__' not in path.parts:
                yield path
    for pattern in ('*.py', 'cydemu/*.py', 'core/*.c', 'preview/*.cpp', 'preview/*.c', 'preview/*.h',
                    'licenses/*.txt', 'deps.sha256', 'README.md', 'THIRD_PARTY.md', 'LICENSE'):
        yield from (ROOT / 'emulator').glob(pattern)
