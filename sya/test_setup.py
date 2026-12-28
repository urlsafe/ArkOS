"""Test a freshly built NSIS installer in a temporary folder on Windows."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import winreg


ROOT=Path(__file__).resolve().parents[1]
KEY=r'Software\Microsoft\Windows\CurrentVersion\Uninstall\SetYourArk'
LINK=Path(os.environ['APPDATA'])/'Microsoft/Windows/Start Menu/Programs/SYA! - SetYourArk!.lnk'


def registered():
    try:
        key=winreg.OpenKey(winreg.HKEY_CURRENT_USER,KEY)
    except FileNotFoundError:
        return None
    with key:
        return winreg.QueryValueEx(key,'UninstallString')[0]


def main():
    if not __debug__ or registered() is not None or LINK.exists() or (Path(os.environ['LOCALAPPDATA'])/'Programs/SetYourArk').exists():
        raise SystemExit('Use a clean test account with no existing SYA! installation and enable assertions.')
    with tempfile.TemporaryDirectory(dir=ROOT/'.pio') as temp:
        folder=Path(temp)/'SYA test'
        uninstaller=folder/'Uninstall.exe'
        # NSIS takes the entire unquoted remainder of the command line after /D= or _?=.
        setup=ROOT/'dist/SYA-Setup-win64.exe'
        try:
            subprocess.run(f'"{setup}" /S /D={folder}',check=True,timeout=120)
            assert LINK.is_file() and registered()==f'"{uninstaller}"'
            exe=folder/'SetYourArk.exe'
            assert exe.read_bytes()==(ROOT/'dist/SetYourArk.exe').read_bytes()
            subprocess.run([exe,'--self-test'],check=True,timeout=60)
        finally:
            if uninstaller.is_file():
                # Run a copy synchronously so the original executable can be removed.
                copy=shutil.copy2(uninstaller,temp)
                subprocess.run(f'"{copy}" /S _?={folder}',check=True,timeout=60)
        assert not LINK.exists() and registered() is None and not folder.exists()
        print('PASS: per-user installation, Start shortcut, installed EXE, uninstall and cleanup')


if __name__=='__main__': main()
