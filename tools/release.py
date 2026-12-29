"""Check every built image, then package sources and firmware. Run after tools/images.py."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import zipfile

from images import ROOT, DIST, ProjectConfig, target
from sources import project_sources


def check_partitions(table, capacity, app_size, packages, dual4):
    second = False
    end, app_found, desks = 0x9000, False, False
    for pos in range(0, len(table), 32):
        magic, typ, sub, offset, size = struct.unpack_from('<HBBII', table, pos)
        if magic == 0xebeb:
            assert table[pos+16:pos+32] == hashlib.md5(table[:pos]).digest(), 'partition checksum'
            break
        assert magic == 0x50aa and offset >= end and size > 0
        end = offset + size
        assert end <= capacity, 'partition outside flash'
        if typ == 0 and sub == 0x10:
            assert offset == 0x10000 and app_size <= size
            app_found = True
        if typ==0 and sub==0x11:
            assert offset%65536==0 and app_size<=size
            second=True
        if table[pos+12:pos+28].rstrip(b'\0')==b'desks':
            assert (typ,sub,size)==(1,2,0x20000)
            assert offset=={4:0x3b0000 if dual4 else 0x310000,8:0x670000,16:0xc90000}[capacity>>20]
            desks=True
    else:
        raise ValueError('Missing partition checksum')
    assert app_found and end == capacity and desks==packages
    assert second == (dual4 or capacity>4<<20)


def check(config, env, version):
    section = 'env:'+env
    packages = Path(config.get('platformio','packages_dir'))
    chip, base = target(config, env)
    build = ROOT/'.pio/build'/env
    app, full = DIST/(base+'-app.bin'), DIST/(base+'.bin')
    desktop = config.get(section,'custom_desktop')
    mb = int(config.get(section,'board_upload.flash_size','4MB')[:-2])
    offset = 0 if chip == 'esp32s3' else 0x1000
    blob = full.read_bytes()
    firmware = app.read_bytes()
    assert blob[0x10000:] == firmware == (build/'firmware.bin').read_bytes()
    local_home = Path.home().as_posix().lower().encode('utf8')
    if len(local_home) > 3:
        assert local_home not in blob.lower().replace(b'\\', b'/'), f'Local path embedded in {env}'
    assert version.encode()+b'\0' in firmware, 'stale version'
    prefix = f'ArkOS-{desktop}-'
    assert ('ArkOS-board:'+base.removeprefix(prefix)+';').encode() in firmware[:0x40000], 'board ID missing in detection window'
    assert set(blob[0x9000:0xe000]) == {255}
    for pos, path in ((offset,build/'bootloader.bin'), (0x8000,build/'partitions.bin'),
                      (0xe000,packages/'framework-arduinoespressif32/tools/partitions/boot_app0.bin')):
        assert blob[pos:pos+path.stat().st_size] == path.read_bytes(), path
    flags=' '.join(config.get(section,'build_flags')).split()
    dual4='-DARKOS_DUAL4' in flags
    check_partitions((build/'partitions.bin').read_bytes(), mb<<20, len(firmware), desktop!='Minimal',dual4)
    for part in (app, build/'bootloader.bin'):
        head = part.read_bytes()[:24]
        assert head[0] == 0xe9 and 1 << (head[3] >> 4) == mb, (env,head.hex())
        assert int.from_bytes(head[12:14], 'little') == (9 if chip == 'esp32s3' else 0)
        info = subprocess.check_output([sys.executable, packages/'tool-esptoolpy/esptool.py',
                                        '--chip',chip,'image_info',part],text=True)
        assert info.count('(valid)') == 2, info
    nm = packages/('toolchain-xtensa-'+chip)/'bin'/('xtensa-'+chip+'-elf-nm'+('.exe' if os.name=='nt' else ''))
    symbols = subprocess.check_output([nm,'-C',build/'firmware.elf'],text=True,errors='replace')
    stick = '-DARKOS_STICK=1' in ' '.join(config.get(section, 'build_flags')).split()
    assert 'Ark::Boot::poll(' in symbols and b'Safe mode is loading' in firmware and b'Error code: K01' in firmware
    assert 'Ark::loadLanguage()' in symbols and 'Запуск безопасного режима'.encode() in firmware, 'missing Russian UI'
    assert ('Aurora::begin()' in symbols) == ('ark_font_m11' in symbols) == (desktop=='Aurora')
    assert ('lua_newstate' in symbols) == (desktop!='Minimal')
    if desktop!='Minimal':
        assert 'Язык: RUS'.encode() in firmware and b'Language: ENG' in firmware
        assert 'Desk::launcher' in symbols and b'https://urlsafe.github.io/ArkOS/apps/' in firmware
        assert all(s in firmware for s in (b'SYA:BEACON ArkOS/1',b'[RunRun]',b'[ZsaSH]',b'No Desk selected'))
        if mb>4 or dual4:
            assert ' T verifyRollbackLater' in symbols and 'esp_ota_mark_app_invalid_rollback_and_reboot' in symbols
            assert b'ArkOS-target:single-slot;' not in firmware
        else:
            assert b'ArkOS-target:single-slot;' in firmware
        assert b'-- ArkApp/1|calculator|' not in firmware, 'Calculator must come from ArkStore'
    if desktop=='Installer':
        assert b'desks\0' in (build/'partitions.bin').read_bytes()
        assert (ROOT/'desktops/minimalaurora.adesk').read_bytes()+b'\0' in firmware, 'stale recovery shell'
        assert (ROOT/'desktops/easywave.adesk').read_bytes()+b'\0' in firmware, 'stale EasyWave'
        assert b'-- ArkOS/2|aurora|' not in firmware
        assert b'https://urlsafe.github.io/ArkOS/desktops/v3/' in firmware and b'/arkos-desktops/v3/' in firmware
    assert ('Minimal::begin()' in symbols) == (desktop=='Minimal')
    assert ('::MA::begin()' in symbols) == (desktop=='MA' and not stick)
    assert ('StickMA::begin()' in symbols) == stick
    assert (b'ArkOS-Installer' in firmware) == (desktop=='Installer')
    assert 'Ark::Weather::poll' in symbols and '_binary_x509_crt_bundle_start' in symbols
    if desktop != 'Minimal':
        assert 'Ark::Audio::monitor' in symbols and b'This is test!' in firmware
        ble=chip=='esp32s3' or '-DARKOS_BLE' in flags
        assert ('NimBLEDevice::init(' in symbols) == ble
        assert ('BluetoothSerial::begin(' in symbols) != ble
    print(f'{env}: {chip}, {mb} MB, {desktop}, {len(firmware)} app bytes, verified',flush=True)
    return [app,full]


def main():
    if not __debug__:
        raise SystemExit('Do not use -O: validation requires assertions')
    config = ProjectConfig(str(ROOT/'platformio.ini'))
    version = json.loads((ROOT/'lib/ArkOS/library.json').read_text())['version']
    bins = []
    for env in sys.argv[1:] or config.envs():
        bins.extend(check(config,env,version))
    if sys.argv[1:]:
        return  # a partial verification never replaces the release
    assert len(set(bins)) == 2*len(config.envs())
    package(version, bins)


def package(version, bins):
    """Package the complete set of images after local or matrix build verification."""
    checksum = DIST/'SHA256SUMS.txt'
    checksum.write_text(''.join(f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n'
                                for p in sorted(bins)), encoding='ascii',newline='\n')
    sources = list(project_sources())
    archive = DIST/f'ArkOS-{version}.zip'
    with zipfile.ZipFile(archive,'w',compression=zipfile.ZIP_DEFLATED) as zipout:
        for path in sorted(sources+bins+[checksum]):
            zipout.write(path, 'ArkOS/'+path.relative_to(ROOT).as_posix())
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None and len(z.namelist())==len(sources)+len(bins)+1
        print(archive, len(z.namelist()), 'files, SHA-256', hashlib.sha256(archive.read_bytes()).hexdigest())


if __name__ == '__main__':
    main()
