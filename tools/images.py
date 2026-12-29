"""Build one or more ArkOS environments and assemble their ESP32 flash images."""
import argparse
from hashlib import sha256
from pathlib import Path
import subprocess
import sys

from platformio.project.config import ProjectConfig

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist"


def target(config, env):
    section = 'env:' + env
    flags = ' '.join(config.get(section, 'build_flags')).split()
    chip = 'esp32s3' if config.get(section, 'board') == 'esp32-s3-devkitc-1' else 'esp32'
    panel = 'st7789' if '-DARKOS_PANEL_ST7789=1' in flags else 'ili9341'
    board = 'e32r28t-' if '-DARKOS_E32R28T=1' in flags else ''
    suffix = board + panel
    if any(flag in flags for flag in ['-DARKOS_CARDPUTER','-DARKOS_BUTTON_BOARD','-DARKOS_STICK_PLUS','-DARKOS_PLUS2_SD']):
        suffix = env.removeprefix('arkos_').replace('_','-')
    elif '-DARKOS_STICK=1' in flags:
        suffix = 'sticks3' if chip == 'esp32s3' else 'stickc-plus2'
    elif chip == 'esp32s3':
        suffix = 's3-16mb-' + panel
    return chip, f"ArkOS-{config.get(section, 'custom_desktop')}-{suffix}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-j", "--jobs", type=int, default=2, help="parallel compiler jobs (default: 2)")
    parser.add_argument('--keep-build', action='store_true', help='avoid deleting other ongoing builds after a config edit')
    parser.add_argument('--all', action='store_true', help='build every environment from platformio.ini')
    parser.add_argument("environments", nargs="*")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    config = ProjectConfig(str(ROOT / "platformio.ini"))
    if args.all and args.environments:
        parser.error('choose --all or a list of environments')
    if args.all:
        args.environments = config.envs()
    if not args.environments:
        args.environments = ['arkos', 'arkos_st7789']
    packages = Path(config.get("platformio", "packages_dir"))
    esptool = packages / "tool-esptoolpy" / "esptool.py"
    app0 = packages / "framework-arduinoespressif32" / "tools" / "partitions" / "boot_app0.bin"
    DIST.mkdir(exist_ok=True)
    for env in args.environments:
        subprocess.run([sys.executable, "-X", "utf8", "-m", "platformio", "run", "-e", env,
                        "-j", str(args.jobs), "-s", *(['--disable-auto-clean'] if args.keep_build else [])],
                       cwd=ROOT, check=True)
        folder = ROOT / ".pio" / "build" / env
        chip, prefix = target(config, env)
        merged = DIST / f"{prefix}.bin"
        app = folder / "firmware.bin"
        parts = [(0 if chip == 'esp32s3' else 0x1000, folder / "bootloader.bin"), (0x8000, folder / "partitions.bin"),
                 (0xE000, app0), (0x10000, app)]
        subprocess.run([sys.executable, esptool, "--chip", chip, "merge_bin", "-o", merged,
                        *(arg for offset, path in parts for arg in (hex(offset), path))], check=True)
        image = merged.read_bytes()
        for offset, path in parts:
            data = path.read_bytes()
            if image[offset:offset + len(data)] != data:
                raise ValueError(f"Incorrect {path.name} at {offset:#x}")
        (DIST / f"{prefix}-app.bin").write_bytes(app.read_bytes())
        print(f"{merged.name}: {len(image)} bytes, SHA-256 {sha256(image).hexdigest()}")


if __name__ == "__main__":
    main()
