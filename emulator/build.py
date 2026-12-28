"""Build the native board model or package CYD Studio on Windows x64. GPL-2.0-or-later."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
import subprocess
import sys
from urllib.request import urlopen
import zipfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'tools'))
from sources import project_sources

DIST = HERE.parent / 'dist'
WORK = HERE.parent / '.pio' / 'freeze'
REV = '2672ce1a0c928a436fe777c117c3ab7ea2c0e87c'
URL = f'https://raw.githubusercontent.com/Wontfallo/CYD-Emulator/{REV}/cyd-emu/'


def dependencies(source, fetch):
    for line in (HERE/'deps.sha256').read_text('ascii').splitlines():
        expected, name = line.split()
        target = HERE / name
        if source:
            data = (source/name).read_bytes()
        elif target.is_file():
            data = target.read_bytes()
        elif fetch:
            print('Downloading', name, flush=True)
            with urlopen(URL + name, timeout=90) as response:
                data = response.read()
        else:
            raise SystemExit(f'Missing {name}. Run build.py --fetch or --from-emu path/to/cyd-emu')
        if target.name in ('SOURCE.txt', 'COPYING'):
            data = data.replace(b'\r\n', b'\n')
        if sha256(data).hexdigest() != expected:
            raise SystemExit(f'Unexpected SHA-256 for {name}; need CYD-Emulator {REV}')
        if source or not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
    print('Verified QEMU, ROMs and Arduino-ESP32 defaults')


def copy(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)


def previews(output):
    root = HERE.parent
    src = HERE/'preview'
    apps = root/'lib/ArkApps/src'
    lib = root/'lib/ArkOS/src'
    output.mkdir(exist_ok=True,parents=True)
    WORK.mkdir(exist_ok=True,parents=True)
    obj=WORK/'json-preview.o'
    subprocess.run(['gcc','-O2','-c',src/'cJSON.c','-o',obj],check=True)
    lua=root/'lib/ArkLua/src'
    runtime=[]
    for source in lua.glob('*.c'):
        target=WORK/(source.stem+'-preview.o')
        subprocess.run(['gcc','-O2','-c',source,'-o',target],check=True)
        runtime.append(target)
    for name, flag in [('stickc-plus2','ARKOS_PLUS2'), ('sticks3','ARKOS_STICKS3'), ('s3-16mb','ARKOS_S3_16MB')]:
        flags=['-D'+flag]
        if name!='stickc-plus2': flags.append('-DCONFIG_IDF_TARGET_ESP32S3')
        if name!='s3-16mb': flags.append('-DARKOS_STICK')
        print('Building preview:',name,flush=True)
        subprocess.run(['g++','-O2','-shared','-static','-std=c++17',*flags,
                        *['-I'+str(p) for p in [src,root/'tests/host',lib,apps,lua]],
                        *src.glob('*.cpp'),*lib.glob('*.cpp'),*apps.glob('*.cpp'),
                        *(root/'src/desktops/MA').glob('*.cpp'),obj,*runtime,'-lgdi32','-o',output/(name+'.dll')],check=True)


def runtime(out):
    # Keep QEMU in a normal CPython process, with the same Windows loader and
    # multiprocessing startup as a source launch. No system Python or pip is used.
    if sys.version_info[:2] != (3,12) or sys.maxsize < 2**32:
        raise SystemExit('Use 64-bit CPython 3.12 on Windows')
    base = Path(sys.base_prefix)
    internal = out/'_internal'
    for name in ('pythonw.exe','python312.dll','vcruntime140.dll'):
        copy(base/name, internal/name)
    for name in ('_bz2.pyd','_ctypes.pyd','_decimal.pyd','_hashlib.pyd','_lzma.pyd','_multiprocessing.pyd',
                 '_overlapped.pyd','_queue.pyd','_socket.pyd','_ssl.pyd','_tkinter.pyd','select.pyd','pyexpat.pyd',
                 'unicodedata.pyd','libffi-8.dll','libcrypto-3-x64.dll','libssl-3-x64.dll','tcl86t.dll','tk86t.dll','zlib1.dll'):
        copy(base/'DLLs'/name,internal/name)
    for name in ('tk8.6','tcl8.6','tcl8'):
        shutil.copytree(base/'tcl'/name, internal/'tcl'/name)
    with zipfile.ZipFile(internal/'python312.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
        for p in (base/'Lib').rglob('*.py'):
            rel=p.relative_to(base/'Lib')
            if not set(rel.parts).intersection(('site-packages','test','tests','idlelib','ensurepip','turtledemo')):
                z.write(p,rel)
    (internal/'python312._pth').write_text('python312.zip\n.\n',encoding='ascii')
    for pattern in ('studio.py','device.py','preview.py','cydemu/*.py'):
        for p in HERE.glob(pattern): copy(p,internal/p.relative_to(HERE))
    subprocess.run(['gcc','-O2','-mwindows','-municode',HERE/'core/launch.c','-o',out/'CYD-Studio.exe'],check=True)


def portable(core):
    out = DIST/'CYD-Studio'
    internal = out/'_internal'
    images = [DIST/f'ArkOS-{desktop}-{panel}.bin' for desktop in ('Aurora','Aurora-e32r28t','MA','MA-e32r28t','Installer','Installer-e32r28t')
              for panel in ('ili9341','st7789')] + [DIST/'ArkOS-Minimal-ili9341.bin']
    version = json.loads((HERE.parent/'lib/ArkOS/library.json').read_text('utf-8'))['version']
    for image in images:
        if not image.exists():
            raise SystemExit(f'Build ArkOS first: missing {image}')
        data = image.read_bytes()
        if (data[0x1000:0x1004] != b'\xe9\x03\x02\x20' or data[0x8000:0x8002] != b'\xaa\x50'
                or data[0x10000:0x10001] != b'\xe9' or version.encode()+b'\0' not in data[0x10000:]):
            raise SystemExit(f'Expected ArkOS {version} for CYD (DIO 40 MHz, 4 MB): {image}')
    if out.exists(): shutil.rmtree(out)
    runtime(out)
    for line in (HERE/'deps.sha256').read_text('ascii').splitlines():
        name = line.split()[1]
        copy(HERE/name, internal/name)
    copy(core, internal/'core/cyd_core.dll')
    for dll in ('stickc-plus2.dll','sticks3.dll','s3-16mb.dll'):
        copy(core.parent/dll,internal/'core'/dll)
    for image in images:
        copy(image, out/'firmware'/image.name)
    for path in project_sources():
        copy(path, out/'source'/path.relative_to(HERE.parent))
    for name in ('README.md', 'LICENSE'):
        copy(HERE/name, out/name)
    licenses = out/'licenses'
    copy(HERE.parent/'tools/fonts/Poppins-OFL.txt', licenses/'Poppins-OFL.txt')
    copy(Path(sys.base_prefix)/'LICENSE.txt', licenses/'CPython.txt')
    # Some standalone Python builds omit Tcl's license. Keep the 8.6.15 copy
    # from https://github.com/tcltk/tcl/blob/core-8-6-15/license.terms as fallback.
    copy(HERE/'licenses/tcl.txt', licenses/'tcl.txt')
    for lang in ('tk', 'tcl'):
        for file in (Path(sys.base_prefix)/'tcl').glob(lang+'8.*/license.terms'):
            copy(file, licenses/(lang+'.txt'))
    archive = DIST/'CYD-Studio-win64.zip'
    with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED) as z:
        for p in sorted(out.rglob('*')):
            if p.is_file():
                z.write(p, p.relative_to(DIST))
    with zipfile.ZipFile(archive) as z:
        if z.testzip() is not None:
            raise ValueError('Bad ZIP data')
    print(archive, archive.stat().st_size, 'bytes, SHA-256', sha256(archive.read_bytes()).hexdigest())


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--portable', action='store_true', help='recreate dist/CYD-Studio and the portable ZIP')
    src = ap.add_mutually_exclusive_group()
    src.add_argument('--from-emu', type=Path, help='import pinned dependencies from a local cyd-emu directory')
    src.add_argument('--fetch', action='store_true', help='download missing dependencies from the pinned commit')
    args = ap.parse_args()
    dependencies(args.from_emu, args.fetch)
    # Windows locks DLLs loaded by a VM. Give the portable build its own output.
    core = (WORK if args.portable else HERE/'core')/'cyd_core.dll'
    core.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(['gcc', '-O2', '-shared', '-Wall', '-Wextra', '-std=c11', '-o', core,
                    'core/cyd_core.c'], cwd=HERE, check=True)
    previews(core.parent)
    if args.portable:
        portable(core)


if __name__ == '__main__':
    main()
