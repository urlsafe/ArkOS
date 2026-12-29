"""Build and smoke-test a native BinInstaller without using a board."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
WORK = ROOT/'.pio/bininstaller'
DIST = ROOT/'dist'


def main():
    if sys.maxsize < 2**32: raise SystemExit('Use 64-bit Python')
    name={'win32':'BinInstaller','linux':'BinInstaller-linux','darwin':'BinInstaller-macos'}[sys.platform]
    license_path=Path(sys.base_prefix)/'LICENSE.txt'
    license_options=['--add-data',f'{license_path}:.'] if license_path.exists() else []
    WORK.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, '-m', 'PyInstaller', '--noconfirm', '--onefile', *(['--windowed'] if sys.platform=='win32' else []),
                    '--log-level', 'WARN', '--name', name, '--distpath', DIST,
                    '--workpath', WORK, '--specpath', WORK, '--paths', ROOT/'tools', '--collect-data', 'esptool',
                    '--recursive-copy-metadata', 'esptool', '--add-data', f'{ROOT}/lib/ArkOS/library.json:.',
                    *license_options, '--add-data', f'{ROOT}/LICENSE:.',
                    '--add-data', f'{ROOT}/emulator/LICENSE:licenses/GPL-2.0',
                    HERE/'installer.py'], check=True)
    exe = DIST/(name+('.exe' if sys.platform=='win32' else ''))
    subprocess.run([exe, '--self-test'], check=True, timeout=90)
    print(exe, exe.stat().st_size, 'bytes, SHA-256', sha256(exe.read_bytes()).hexdigest())


if __name__ == '__main__':
    main()
