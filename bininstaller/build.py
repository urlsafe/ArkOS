"""Build and smoke-test the single Windows release asset without using a board."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
WORK = ROOT/'.pio/bininstaller'
DIST = ROOT/'dist'


def main():
    if sys.platform != 'win32' or sys.maxsize < 2**32:
        raise SystemExit('Use 64-bit Python on Windows')
    WORK.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, '-m', 'PyInstaller', '--noconfirm', '--onefile', '--windowed',
                    '--log-level', 'WARN', '--name', 'BinInstaller', '--distpath', DIST,
                    '--workpath', WORK, '--specpath', WORK, '--collect-data', 'esptool',
                    '--recursive-copy-metadata', 'esptool', '--add-data', f'{ROOT}/lib/ArkOS/library.json:.',
                    '--add-data', f'{sys.base_prefix}/LICENSE.txt:.', '--add-data', f'{ROOT}/LICENSE:.',
                    HERE/'installer.py'], check=True)
    exe = DIST/'BinInstaller.exe'
    subprocess.run([exe, '--self-test'], check=True, timeout=90)
    print(exe, exe.stat().st_size, 'bytes, SHA-256', sha256(exe.read_bytes()).hexdigest())


if __name__ == '__main__':
    main()
