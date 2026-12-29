"""Generate experimental ArkOS Installer environments for external ST7789 + A/B + microSD."""
import argparse
import csv
from hashlib import sha256
import io
import json
from pathlib import Path
import re
import subprocess
import sys

from platformio.project.config import ProjectConfig

ROOT = Path(__file__).resolve().parents[1]
INI = ROOT/'platformio.ini'
INDEX = ROOT/'docs/boards.csv'
PINS = ('TFT_MOSI', 'TFT_SCLK', 'TFT_CS', 'TFT_DC', 'TFT_RST', 'ARK_BL', 'ARK_A', 'ARK_B',
        'ARKOS_AUX_RX', 'ARKOS_AUX_TX', 'ARKOS_SD_CS', 'ARKOS_SD_CLK', 'ARKOS_SD_MOSI', 'ARKOS_SD_MISO')
RADIO = ('ARKOS_RADIO_CS', 'ARKOS_RADIO_CLK', 'ARKOS_RADIO_MOSI', 'ARKOS_RADIO_MISO')


def profiles():
    root = Path(ProjectConfig(str(INI)).get('platformio', 'platforms_dir'))/'espressif32'
    if not (root/'platform.json').exists() or json.loads((root/'platform.json').read_text())['version']!='6.9.0':
        raise SystemExit('Install the project platform first: pio pkg install -e arkos_buttons_esp32')
    for path in sorted((root/'boards').glob('*.json'), key=lambda p:p.stem.lower()):
        data = json.loads(path.read_text('utf8'))
        chip, size = data['build']['mcu'], data['upload'].get('flash_size')
        if chip not in ('esp32','esp32s3') or 'arduino' not in data['frameworks'] or size not in ('4MB','8MB','16MB'):
            continue
        if not re.fullmatch('[a-zA-Z0-9_-]+',path.stem):
            raise ValueError(path)
        yield path.stem, (data['name'],chip,int(size[:-2]))


def index(boards):
    out = io.StringIO()
    writer = csv.writer(out,lineterminator='\n')
    writer.writerow(('PlatformIO ID','Model','MCU','Flash MB','Status'))
    for board, (name,chip,mb) in boards.items():
        writer.writerow((board,name,chip,mb,'Experimental / external peripherals / unverified'))
    return out.getvalue()


def configuration(board, chip, mb, pins):
    s3 = chip=='esp32s3'
    # Leave serial, USB, flash and PSRAM alone, including octal memory on S3.
    allowed = (set(range(19)) | {21} | set(range(38,43)) | set(range(45,49)) if s3 else
               {0,2,4,5,12,13,14,15,18,19,21,22,23,25,26,27,32,33,34,35,36,39})
    if len(pins) not in (len(PINS),len(PINS)+len(RADIO)) or len(set(pins))!=len(pins):
        raise ValueError('Specify 14 distinct GPIOs, optionally followed by 4 separate radio GPIOs')
    for role,pin in zip(PINS+RADIO,pins):
        if pin not in allowed or (role not in ('ARKOS_SD_MISO','ARKOS_RADIO_MISO') and
                                  (pin==46 if s3 else pin>=34)):
            raise ValueError(f'GPIO{pin} unavailable for {role}')
    digest = sha256(board.encode('ascii')+bytes(pins)).hexdigest()[:12]
    name = 'custom-'+board[:30].lower().replace('_','-')+'-'+digest
    header = f'#define ARKOS_CUSTOM_BOARD "{name}"\n#define ARKOS_CUSTOM_PINS\n'
    header += ''.join(f'#define {role} {pin}\n' for role,pin in zip(PINS+RADIO,pins))
    flags = ['${buttons.build_flags}',f'-DARKOS_FLASH_MB={mb}']
    if s3: flags.extend(['-DARKOS_BUTTON_S3','-DARDUINO_USB_CDC_ON_BOOT=1'])
    if mb==4: flags.append('-DARKOS_DUAL4')
    if not s3: flags.append('-DARKOS_BLE')
    table = 'dual4' if mb==4 else f'desks{mb}'
    section = f'''
[env:{name}]
extends = stick_installer
board = {board}
board_build.f_flash = {80000000 if s3 else 40000000}L
board_upload.flash_size = {mb}MB
board_upload.maximum_size = {mb<<20}
board_build.partitions = include/{table}.csv
lib_ignore = ${{env:s3_16mb.lib_ignore}}
lib_deps = ${{env:s3_16mb.lib_deps}}
build_flags = -include .pio/{name}.h {' '.join(flags)}
'''
    return name, header, section


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('board',nargs='?')
    parser.add_argument('--pins',help=','.join(PINS)+' [,'+','.join(RADIO)+']')
    parser.add_argument('--build',action='store_true',help='compile only; never flash')
    parser.add_argument('-j','--jobs',type=int,default=1,help='compiler jobs (default: 1)')
    parser.add_argument('--export',action='store_true',help='refresh docs/boards.csv')
    parser.add_argument('--check',action='store_true',help='validate index and generated configurations')
    args = parser.parse_args()
    if args.jobs<1: parser.error('--jobs must be positive')
    boards = dict(profiles())
    if args.export:
        INDEX.write_text(index(boards),encoding='utf8',newline='\n')
        return
    if args.check:
        if len(boards)<=120 or INDEX.read_text('utf8')!=index(boards): raise ValueError('Refresh board index')
        for board,(_,chip,mb) in boards.items():
            pins = ([11,12,10,9,8,7,4,5,41,42,40,39,38,47] if chip=='esp32s3' else
                    [23,18,21,19,22,25,32,33,27,26,13,14,4,34])
            name,header,section=configuration(board,chip,mb,pins)
            assert name in section and name in header and len(name)<55
            assert f'board_build.f_flash = {80000000 if chip=="esp32s3" else 40000000}L' in section
            assert ('-DARDUINO_USB_CDC_ON_BOOT=1' in section)==(chip=='esp32s3')
            for invalid in (pins[:-1], pins[:-1]+[pins[0]], [99]+pins[1:], [46 if chip=='esp32s3' else 35]+pins[1:]):
                try: configuration(board,chip,mb,invalid)
                except ValueError: continue
                raise AssertionError(invalid)
        print(len(boards),'experimental configurations and GPIO validation passed')
        return
    if not args.board:
        if args.pins or args.build: parser.error('Choose a board ID first')
        print(index(boards),end='')
        return
    if args.board not in boards or not args.pins: parser.error('Choose a listed ID and set --pins from the schematic')
    model,chip,mb = boards[args.board]
    try:
        name,header,section = configuration(args.board,chip,mb,[int(i) for i in args.pins.split(',')])
    except ValueError as e:
        parser.error(str(e))
    out = ROOT/'.pio'
    out.mkdir(exist_ok=True)
    (out/(name+'.h')).write_text(header,encoding='ascii')
    conf = out/(name+'.ini')
    conf.write_text(INI.read_text('utf8')+'\n'+section,encoding='utf8')
    print('Experimental:',model,chip,mb,'MB. Confirm external wiring and strap pins before use.\n',header,conf)
    if args.build:
        subprocess.run([sys.executable,'-m','platformio','run','--project-conf',conf,'--disable-auto-clean',
                        '-e',name,'-j',str(args.jobs)],cwd=ROOT,check=True)
        image = out/'build'/name/'firmware.bin'
        data = image.read_bytes()
        if f'ArkOS-board:{name};'.encode() not in data[:0x40000]: raise ValueError('Missing board marker')
        print('Application only:',image,'SHA-256:',sha256(data).hexdigest())


if __name__=='__main__':
    main()
