"""Build the Windows x64 app, smoke-test it offline and create a user installer."""
from pathlib import Path
import hashlib
import shutil
import subprocess
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
OUT=ROOT/'dist'
WORK=ROOT/'.pio/sya'


def main():
    if sys.platform!='win32' or sys.maxsize<2**32:
        raise SystemExit('Use 64-bit Python on Windows')
    nsis=shutil.which('makensis') or r'C:\Program Files (x86)\NSIS\makensis.exe'
    WORK.mkdir(exist_ok=True,parents=True)
    subprocess.run([sys.executable,'-m','PyInstaller','--noconfirm','--onefile','--windowed',
                    '--log-level','WARN','--name','SetYourArk','--distpath',OUT,'--workpath',WORK,
                    '--paths',ROOT/'tools','--specpath',WORK,HERE/'sya.py'],check=True)
    subprocess.run([OUT/'SetYourArk.exe','--self-test'],timeout=60,check=True)
    shutil.copyfile(Path(sys.base_prefix)/'LICENSE.txt',WORK/'Python.txt')
    subprocess.run([nsis,'/V2','/INPUTCHARSET','UTF8',HERE/'setup.nsi'],cwd=HERE,check=True)
    path=OUT/'SYA-Setup-win64.exe'
    print(path,hashlib.sha256(path.read_bytes()).hexdigest())


if __name__=='__main__': main()
