"""Run deterministic C++ driver tests on a PC with GCC, without PlatformIO."""
from pathlib import Path
import hashlib
import os
import subprocess
import sys
import desks

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'.pio/host'
LIB = ROOT/'lib/ArkOS/src'
FAKES = ROOT/'tests/host'


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True, timeout=360 if args[0]=='g++' else 120)


def main():
    OUT.mkdir(exist_ok=True, parents=True)
    for ext, digest in [('c', '298581a04a36c0165da4b0aade235c23088cb2faa58651d720ea2f3706ed0b0d'),
                        ('h', '25b0145150d500498e4d209cec69c18c42cf818bffcc54690be3b895a2a16dee')]:
        src = ROOT/'emulator/preview'/('cJSON.'+ext)
        data = src.read_bytes().replace(b'\r\n', b'\n')
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f'Unexpected contents: {src}')
        (OUT/src.name).write_bytes(data)
    run('gcc','-c', OUT/'cJSON.c','-o',OUT/'cJSON.o')
    cpp = ['g++','-std=c++17','-I'+str(FAKES),'-I'+str(LIB),'-I'+str(OUT)]
    suffix = '.exe' if os.name=='nt' else ''
    target=OUT/('storage'+suffix)
    crypto=['-lmbedcrypto'] if os.environ.get('ARK_TEST_MBEDTLS') else []
    run(*cpp,'-DARK_STORAGE_TEST',*(['-DARK_GCM_TEST'] if crypto else []),
        FAKES/'storage.cpp',LIB/'Storage.cpp',*crypto,'-o',target)
    run(target)
    if crypto:
        target=OUT/('networks'+suffix)
        run(*cpp,'-DARK_STORAGE_TEST','-DARK_GCM_TEST',FAKES/'networks.cpp',LIB/'SavedNetworks.cpp',
            LIB/'Storage.cpp','-lmbedcrypto','-o',target)
        run(target)
    target=OUT/('ota'+suffix)
    run(*cpp,'-DARDUINO_ARCH_ESP32','-DARKOS_S3_16MB','-DCONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=1',
        FAKES/'ota.cpp',LIB/'Firmware.cpp','-o',target)
    run(target)
    for flag in ['ARKOS_PANEL_ILI9341','ARKOS_E32R28T','ARKOS_S3_16MB']:
        target=OUT/('touch-'+flag+suffix)
        run(*cpp,'-DWITH_TOUCH','-D'+flag,FAKES/'touch.cpp',LIB/'internal/Touch.cpp','-o',target)
        run(target)
    objects=[OUT/'cJSON.o']
    for source in LIB.glob('*.cpp'):
        obj=OUT/(source.stem+'.o')
        run(*cpp,'-c',source,'-o',obj)
        objects.append(obj)
    for name in ['check','services']:
        target=OUT/(name+suffix)
        run(*cpp,FAKES/(name+'.cpp'),*objects,'-o',target)
        run(target,*(sys.argv[1:] if name=='services' else []))
    apps=ROOT/'lib/ArkApps/src'
    desks.build(OUT/'shop')
    desks.build(OUT/'arkstore',apps=True)
    with (OUT/'Recovery.h').open('w') as header:
        for var, name in [('recovery','minimalaurora'), ('easywave','easywave')]:
            data=(OUT/'shop'/(name+'.adesk')).read_bytes()
            header.write(f'static const char {var}[] = "' + ''.join(f'\\x{b:02x}' for b in data) + '";\n')
    installer=ROOT/'src/desktops/Installer'
    lua=ROOT/'lib/ArkLua/src'
    runtime=[]
    for source in lua.glob('*.c'):
        obj=OUT/(source.stem+'.o')
        run('gcc','-c',source,'-o',obj)
        runtime.append(obj)
    ui=['-I'+str(lua),'-I'+str(apps),*apps.glob('*.cpp'),*runtime]
    for stick in [True,False]:
        target=OUT/(('installer-stick' if stick else 'installer-touch')+suffix)
        platform=['-DARKOS_STICK','-DARKOS_PLUS2',ROOT/'src/desktops/MA/Stick.cpp',*LIB.glob('*.cpp'),OUT/'cJSON.o'] if stick else objects
        run(*cpp,'-DARKOS_INSTALLER',*ui,FAKES/'installer.cpp',*installer.glob('*.cpp'),*platform,'-o',target)
        run(target)
        run(target,'--system')
        run(target,'--wave')
        run(target,*sorted((ROOT/'apps').glob('*.apa')))
    target=OUT/('test-apps'+suffix)
    run(*cpp,*ui,FAKES/'apps.cpp',ROOT/'src/desktops/MA/MA.cpp',*objects,'-o',target)
    run(target)
    for stick in ['ARKOS_PLUS2','ARKOS_STICKS3']:
        target=OUT/(stick+suffix)
        flags=['-DCONFIG_IDF_TARGET_ESP32S3'] if stick=='ARKOS_STICKS3' else []
        run(*cpp,*flags,'-DARKOS_STICK','-D'+stick,*ui,
            FAKES/'stick.cpp',ROOT/'src/desktops/MA/Stick.cpp',*LIB.glob('*.cpp'),OUT/'cJSON.o','-o',target)
        run(target)
    target=OUT/('s3'+suffix)
    run(*cpp,'-DCONFIG_IDF_TARGET_ESP32S3','-DARKOS_S3_16MB',FAKES/'s3.cpp',*LIB.glob('*.cpp'),
        OUT/'cJSON.o','-o',target)
    run(target)


if __name__=='__main__':
    main()
