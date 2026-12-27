"""Smoke-test an ArkOS image on an isolated virtual CYD (Windows, cydemu)."""
import argparse
import multiprocessing
from pathlib import Path
import sys
import tempfile
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("emulator", type=Path, help="path to the cyd-emu directory")
    parser.add_argument("image", type=Path, help="merged firmware or PlatformIO build directory")
    parser.add_argument("--minimal", action="store_true")
    parser.add_argument("--st7789", action="store_true")
    parser.add_argument("--e32r28t", action="store_true")
    parser.add_argument("--out", type=Path, default=Path(".pio/screenshots"))
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    # QEMU keeps the flash files open for the lifetime of its process. Keep the
    # device separate from any running emulator, including CYDEMU_STATE overrides.
    with tempfile.TemporaryDirectory(dir=args.out.resolve()) as state:
        worker = multiprocessing.get_context("spawn").Process(target=exercise, args=(args, state))
        worker.start()
        worker.join()
        if worker.exitcode:
            raise SystemExit(f"Virtual CYD exited with code {worker.exitcode}")


def exercise(args, state):
    sys.path.insert(0, str(args.emulator.resolve()))
    from cydemu.boards import get_board
    from cydemu.flashimg import FlashChip
    from cydemu.machine import Machine
    from cydemu.png import encode_png

    board = ("e32r28t" if args.e32r28t else "esp32-2432s028r") + ("-st7789" if args.st7789 else "")
    chip = FlashChip(Path(state))
    chip.ensure_efuse()
    chip.flash(args.image.resolve())
    # A small translation cache keeps the test usable alongside a compiler.
    device = Machine(get_board(board), chip.path, chip.efuse_path, extra_args=["-accel", "tcg,tb-size=32"])
    serial = bytearray()

    def until(predicate, label, seconds=120):
        deadline = time.monotonic() + seconds
        while True:
            chunk = device.uart_read()
            if chunk:
                serial.extend(chunk)
                print(chunk.decode(errors="replace"), end="", flush=True)
            status = device.status()
            assert not status["exited"] and not status["resets"], status
            if predicate(status):
                return
            if time.monotonic() >= deadline:
                raise TimeoutError(f"Waiting for {label}: {status}")
            time.sleep(0.02)

    def expect(text):
        marker = text.encode()
        until(lambda s: marker in serial, text)
        del serial[:serial.index(marker) + len(marker)]

    def advance(ms):
        target = device.virtual_ms() + ms
        until(lambda s: s["virtual_ms"] >= target and not device.events_pending(), f"{target} ms")

    def shot(name, settle=100):
        until(lambda s: s["display"]["idle_virtual_ms"] >= settle, name)
        w, h, rgb = device.frame()
        assert (w, h) == (320, 240) and any(rgb), name
        (args.out / (name + ".png")).write_bytes(encode_png(w, h, rgb, 2))
        return rgb

    def tap(x, y):
        before = device.status()
        device.touch_event(0, True, x, y)
        device.touch_event(120, False)
        advance(210)
        until(lambda s: s["display"]["idle_virtual_ms"] >= 80, f"tap at {x},{y}")
        after = device.status()
        samples = after["touch"]["conversions"] - before["touch"]["conversions"]
        pixels = after["display"]["pixels_written"] - before["display"]["pixels_written"]
        print(f"Tap ({x}, {y}): {samples} conversions, {pixels} pixels", flush=True)
        assert samples > 0

    def boot_button():
        device.pin_event(0, device.pins["boot"], 0)
        device.pin_event(150, device.pins["boot"], 1)
        advance(200)

    if args.minimal:
        expect("desktop: Minimal")
        advance(650)
        shot("minimal")
        tap(160, 120)
        assert 0.20 < device.status()["backlight"]["brightness"] < 0.3
        boot_button()
        assert device.status()["backlight"]["brightness"] > 0.95
    else:
        expect("[ui] splash")
        advance(1200)
        shot("boot", 0)
        expect("[ui] home")
        shot("home")
        tap(299, 222)
        expect("[ui] Settings")
        shot("settings")
        tap(283, 28)
        expect("[ui] home")
        tap(109, 40)
        expect("[ui] Wi-Fi")
        wifi = shot("wifi")
        tap(160, 170)
        keyboard = shot("keyboard")
        assert keyboard != wifi
        tap(16, 88)     # q
        tap(288, 184)   # Next
        tap(144, 88)    # t
        password = shot("password")
        assert keyboard[:320*40*3] != password[:320*40*3]
        # Two different single-character passwords should render identically.
        tap(224, 184)   # Del
        assert device.frame()[2][:320*40*3] != password[:320*40*3]
        tap(16, 88)
        assert device.frame()[2][:320*40*3] == password[:320*40*3]
        boot_button()
        expect("[ui] home")
        tap(179, 40)
        expect("[ui] Bluetooth")
        shot("bluetooth")
        tap(21, 222)
        expect("[ui] home")
        tap(39, 40)
        expect("[ui] Settings")
    assert device.status()["touch"]["conversions"] > 0
    print(f"Passed: {board}, {args.image}", flush=True)


if __name__ == "__main__":
    main()
