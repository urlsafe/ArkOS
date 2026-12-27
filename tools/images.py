"""Build one or more ArkOS environments and assemble their ESP32 flash images."""
import argparse
from hashlib import sha256
from pathlib import Path
import subprocess
import sys

from platformio.project.config import ProjectConfig

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-j", "--jobs", type=int, default=2, help="parallel compiler jobs (default: 2)")
    parser.add_argument("environments", nargs="*", default=["cyd_ili9341", "cyd_st7789"])
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    config = ProjectConfig(str(ROOT / "platformio.ini"))
    packages = Path(config.get("platformio", "packages_dir"))
    esptool = packages / "tool-esptoolpy" / "esptool.py"
    app0 = packages / "framework-arduinoespressif32" / "tools" / "partitions" / "boot_app0.bin"
    DIST.mkdir(exist_ok=True)
    for env in args.environments:
        subprocess.run([sys.executable, "-X", "utf8", "-m", "platformio", "run", "-e", env,
                        "-j", str(args.jobs), "-s"], cwd=ROOT, check=True)
        folder = ROOT / ".pio" / "build" / env
        desktop = config.get("env:" + env, "custom_desktop")
        flags = config.get("env:" + env, "build_flags")
        panel = "st7789" if "-DARKOS_PANEL_ST7789=1" in flags else "ili9341"
        board = "e32r28t-" if "-DARKOS_E32R28T=1" in flags else ""
        prefix = f"ArkOS-{desktop}-{board}{panel}"
        merged = DIST / f"{prefix}.bin"
        app = folder / "firmware.bin"
        parts = [(0x1000, folder / "bootloader.bin"), (0x8000, folder / "partitions.bin"),
                 (0xE000, app0), (0x10000, app)]
        subprocess.run([sys.executable, esptool, "--chip", "esp32", "merge_bin", "-o", merged,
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
