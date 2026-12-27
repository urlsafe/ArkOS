"""Smoke-test an ArkOS image on an isolated virtual CYD (Windows, cydemu)."""
import argparse
import hashlib
import json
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
    parser.add_argument("--ma", action="store_true", help="Minimal Aurora (no splash)")
    parser.add_argument('--installer', action='store_true', help='exercise offline setup and USB package installation')
    parser.add_argument('--safe', action='store_true', help='test Check bypass and SafeMod instead of starting the desktop')
    parser.add_argument("--st7789", action="store_true")
    parser.add_argument("--e32r28t", action="store_true")
    parser.add_argument("--typing", action="store_true", help="compare fast and slow typing via the display")
    parser.add_argument('--smoke', action='store_true', help='only check boot, both swipes and Settings')
    parser.add_argument("--noise", type=int, default=0, help="XPT noise amplitude, requires the ArkOS emulator")
    parser.add_argument("--out", type=Path, default=Path(".pio/screenshots"))
    args = parser.parse_args()
    if args.typing and (args.minimal or args.smoke):
        parser.error('--typing needs the full Aurora or MA scenario')
    args.out.mkdir(parents=True, exist_ok=True)
    # QEMU keeps the flash files open for the lifetime of its process. Keep the
    # device separate from any running emulator, including CYDEMU_STATE overrides.
    with tempfile.TemporaryDirectory(dir=args.out.resolve()) as state:
        for restart in ([False, True] if args.installer and not args.safe else [False]):
            worker = multiprocessing.get_context("spawn").Process(target=exercise, args=(args, state, restart))
            worker.start()
            worker.join()
            if worker.exitcode:
                raise SystemExit(f"Virtual CYD exited with code {worker.exitcode}")


def exercise(args, state, restart=False):
    sys.path.insert(0, str(args.emulator.resolve()))
    from cydemu.boards import get_board
    from cydemu.flashimg import FlashChip
    from cydemu.machine import Machine
    from cydemu.png import encode_png

    board = ("e32r28t" if args.e32r28t else "esp32-2432s028r") + ("-st7789" if args.st7789 else "")
    chip = FlashChip(Path(state))
    chip.ensure_efuse()
    if not restart:
        chip.flash(args.image.resolve())
    # A small translation cache keeps the test usable alongside a compiler.
    device = Machine(get_board(board), chip.path, chip.efuse_path, extra_args=["-accel", "tcg,tb-size=32"])
    if args.noise:
        device.set_noise(args.noise)
    serial = bytearray()
    started = time.monotonic()

    def until(predicate, label, seconds=300):
        deadline = time.monotonic() + seconds
        while True:
            chunk = device.uart_read()
            if chunk:
                serial.extend(chunk)
                print(chunk.decode(errors="replace"), end="", flush=True)
                assert b'WDT_SYS_RESET' not in serial, 'guest watchdog reset during test'
                assert not any(marker in serial for marker in (b'[boot] Panic', b'[boot] Kernel error', b'Guru Meditation Error')), 'guest startup failure'
                if args.safe:
                    assert b'[ark]' not in serial and b'[boot] Destroyed' not in serial, 'SafeMod unavailable'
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
        print(f"{text}: {device.virtual_ms()} ms on device, {time.monotonic()-started:.2f} s on host", flush=True)

    def advance(ms):
        target = device.virtual_ms() + ms
        until(lambda s: s["virtual_ms"] >= target and not device.events_pending(), f"{target} ms")

    def shot(name, settle=32):
        until(lambda s: s["display"]["idle_virtual_ms"] >= settle, name)
        w, h, rgb = device.frame()
        assert (w, h) == (320, 240) and any(rgb), name
        (args.out / (name + ".png")).write_bytes(encode_png(w, h, rgb, 2))
        return rgb

    def swipe(x, end):
        before = device.status()['display']['pixels_written']
        device.touch_event(0, True, x, 135)
        device.touch_event(32, True, (x + end)//2, 135)
        device.touch_event(64, True, end, 135)
        device.touch_event(96, False)
        advance(116)
        until(lambda s: s['display']['pixels_written']>before and s['display']['idle_virtual_ms']>=32,
              'swipe redraw')
        pixels = device.status()['display']['pixels_written'] - before
        print(f'Swipe: {pixels} pixels', flush=True)
        assert 0 < pixels < 40000, 'page change must preserve the clock, weather and panel'

    def tap(x, y):
        before = device.status()
        if hasattr(device, 'touch_series'):
            device.touch_series([(x,y)], 55, 80)
        else:
            device.touch_event(0, True, x, y)
            device.touch_event(55, False)
        advance(78)
        until(lambda s: s['display']['idle_virtual_ms'] >= 20, f'tap at {x},{y}')
        after = device.status()
        samples = after["touch"]["conversions"] - before["touch"]["conversions"]
        pixels = after["display"]["pixels_written"] - before["display"]["pixels_written"]
        last_write = after['virtual_ms'] - after['display']['idle_virtual_ms']
        delta = last_write - before['virtual_ms'] - 55
        timing = f'last draw ~{delta} ms after release' if pixels and delta >= 0 else 'no draw seen after release'
        print(f"Tap ({x}, {y}): {samples} conversions, {pixels} pixels, {timing}", flush=True)
        if not samples:
            shot('missed', 0)
            advance(1200)  # keep UART diagnostics if the guest stopped responding
            raise AssertionError((before,after,device.status()))

    def boot_button():
        device.pin_event(0, device.pins["boot"], 0)
        device.pin_event(150, device.pins["boot"], 1)
        advance(200)

    version = json.loads((Path(__file__).resolve().parents[1]/'lib/ArkOS/library.json').read_text('utf8'))['version']
    expect('[boot] Check')
    if not restart:
        check = shot('check')
        assert set(check)=={0,255}
    if args.safe:
        for _ in range(3): boot_button()
        expect('[boot] skipped')
    expect('[boot] ArkOS')
    if not restart:
        ready = shot('arkos')
        assert set(ready)=={0,255} and check!=ready
    if args.safe:
        for _ in range(2): boot_button()
        expect('[boot] SafeMod')
        expect('Read-only diagnostics')
        shot('safe')
        assert b'[installer]' not in serial and b'[ark]' not in serial
        assert device.uart_write(b'ARK:BEGIN\n')==10
        advance(3500)  # include three idle-hook samples
        assert b'ARK:READY' not in serial and b'[status]' not in serial and b'[ui]' not in serial
        print('Passed: triple BOOT, double BOOT and isolated SafeMod')
        return
    if args.installer:
        expect(f'[ark] ArkOS {version}, desktop: ArkOS-Installer')
        expect('[installer] menu')
        if restart:
            expect('[ui] splash')
            expect('[installer] starting aurora')
            expect('[ui] home')
            shot('offline-reboot')
            return
        shot('installer')
        tap(100,51)
        expect('[installer] Wi-Fi')
        shot('setup')
        tap(40,220)
        expect('[installer] menu')
        tap(100,86)
        expect('[ui] home')
        expect('[installer] starting minimalaurora')
        shot('minimal-aurora')
        swipe(260,55)
        expect('[ui] page 2')
        def reopen():
            tap(299,222)
            expect('[ui] Settings')
            tap(229,182)
            expect('[installer] menu')
            advance(50)
        def send(text,reply):
            cmd=(text+'\n').encode('ascii')
            assert device.uart_write(cmd)==len(cmd)
            until(lambda s: reply.encode() in serial,reply,15)
            del serial[:serial.index(reply.encode())+len(reply)]
        def install(key, corrupt=False, invalid=None):
            data=invalid or (Path(__file__).resolve().parents[1]/'desktops'/(key+'.adesk')).read_bytes()
            send('ARK:BEGIN','ARK:READY')
            for i in range(0,len(data),64):
                send('ARK:DATA:'+data[i:i+64].hex(),'ARK:ACK')
            send('ARK:END:'+('0'*64 if corrupt else hashlib.sha256(data).hexdigest()),
                 'ARK:ERROR' if corrupt or invalid else 'ARK:SAVED')
        reopen()
        if not args.smoke:
            install('ember')
            expect('[installer] starting ember')
            shot('ember')
            reopen()
            install('terminal')
            expect('[installer] starting terminal')
            shot('terminal')
            tap(130,76)
            expect('[ui] Settings')
            tap(225,182)
            expect('[installer] menu')
        install('aurora')
        expect('[installer] starting aurora')
        expect('[ui] home')
        shot('aurora')
        advance(100)
        swipe(260,55)
        expect('[ui] page 2')
        swipe(55,260)
        expect('[ui] page 1')
        reopen()
        install('ember',corrupt=True)
        expect('[installer] menu')
        shot('rejected')
        if not args.smoke:
            for code,screen in [(b'while true do end','Warning'),(b'bad syntax +','Desk Error')]:
                install(None,invalid=b'-- ArkOS/2|bad|Bad|Test\n'+code)
                expect('[boot] '+screen)
                shot(screen.lower().replace(' ','-'))
                boot_button()
                expect('[installer] menu')
        return
    expect(f'[ark] ArkOS {version}, desktop: ' + ('Minimal' if args.minimal else 'MA' if args.ma else 'Aurora'))
    if args.minimal:
        advance(650)
        shot("minimal")
        tap(160, 120)
        assert 0.20 < device.status()["backlight"]["brightness"] < 0.3
        boot_button()
        assert device.status()["backlight"]["brightness"] > 0.95
    else:
        if not args.ma:
            expect("[ui] splash")
            advance(150)
            shot("boot", 0)
        expect("[ui] home")
        home = shot("home")
        swipe(260, 55)
        expect('[ui] page 2')
        assert shot('page2')[:320*90*3] != home[:320*90*3]
        if not args.smoke:
            tap(179, 40)
            expect('[ui] Weather')
            shot('weather')
            tap(296, 20)
            expect('[ui] home')
        swipe(55, 260)
        expect('[ui] page 1')
        assert shot('page1')[:320*90*3] == home[:320*90*3]
        tap(299, 222)
        expect("[ui] Settings")
        shot("settings")
        if args.smoke:
            print(f'Passed smoke: {board}, {args.image}', flush=True)
            return
        tap(160, 182)
        expect('[ui] About')
        shot('about')
        tap(296, 20)
        expect('[ui] Settings')
        tap(283, 28)
        expect("[ui] home")
        tap(109, 40)
        expect("[ui] Wi-Fi")
        wifi = shot("wifi")
        tap(160, 170)
        keyboard = shot("keyboard")
        assert keyboard != wifi
        if args.typing:
            # Do not wait for the UI to settle between keys: a real user doesn't.
            # Compare the resulting LCD pixels with a deliberately slow sequence.
            field = 320 * 40 * 3
            tap(304, 120)  # ASCII 0x60, TFT font 2 normally draws a degree symbol
            grave = shot('grave')
            for i in range(4):
                pos = ((14+i)*320 + 66+i)*3
                assert grave[pos:pos+6] == b'\xff'*6, 'incorrect backtick glyph'
            tap(224, 184)
            assert device.frame()[2][:field] == keyboard[:field]
            xs = [16 + 32*i for i in range(8)]
            for x in xs:
                tap(x, 88)
            reference = shot("slow")
            for _ in xs:
                tap(224, 184)
            assert device.frame()[2][:field] == keyboard[:field]
            if hasattr(device, 'touch_series'):
                device.touch_series([(x, 88) for x in xs], 42, 62)
            else:
                for i, x in enumerate(xs):
                    device.touch_event(62*i, True, x, 88)
                    device.touch_event(62*i + 42, False)
            advance(62*len(xs) + 120)
            burst = shot("fast")
            assert burst[:field] == reference[:field], 'fast qwertyui differs from slow input'
            print('Fast typing matched: 8 keys, 42 ms down / 20 ms up', flush=True)
            tap(32, 184)   # ABC
            upper = shot('upper')
            tap(96, 184)   # !@#
            symbols = shot('symbols')
            tap(96, 184)   # abc
            assert len({frame[field:320*168*3] for frame in (keyboard, upper, symbols)}) == 3
            assert device.frame()[2][field:320*168*3] == keyboard[field:320*168*3]
            device.touch_event(0, True, 16, 88)
            device.touch_event(25, True, 80, 88)
            device.touch_event(70, False)
            advance(210)
            assert device.frame()[2][:field] == reference[:field], 'drag entered a key'
        tap(16, 88)     # q
        tap(288, 184)   # Next
        # A highlighted Next key can be followed by a stalled guest. Check both
        # the field label and the Join button, independent of previously typed text.
        key = shot('key')
        def crop(frame, x, y, w, h):
            return b''.join(frame[(i*320+x)*3:(i*320+x+w)*3] for i in range(y,y+h))
        for rect in ((0,0,65,40), (264,174,48,20)):
            assert crop(key,*rect) != crop(keyboard,*rect), 'Next did not open the password keyboard'
        tap(144, 88)    # t
        password = shot("password")
        assert keyboard[:320*40*3] != password[:320*40*3]
        # Two different single-character passwords should render identically.
        tap(224, 184)   # Del
        assert device.frame()[2][:320*40*3] != password[:320*40*3]
        tap(16, 88)
        assert device.frame()[2][:320*40*3] == password[:320*40*3]
        if args.typing:
            tap(30, 20)     # return to SSID without losing input
            tap(288, 184)
            assert device.frame()[2][:field] == password[:field]
        boot_button()
        expect("[ui] home")
        tap(179, 40)
        expect("[ui] Bluetooth")
        shot("bluetooth")
        tap(21, 222)
        expect('[ui] Apps')
        menu = shot('menu')
        tap(55, 113)
        assert shot('audio') != menu
        tap(204, 76)
        expect('[ui] Speaker')
        level = shot('speaker')
        tap(265, 168)
        assert device.frame()[2][:320*135*3] != level[:320*135*3]
        tap(50, 168)
        assert device.frame()[2][:320*135*3] == level[:320*135*3]
        tap(299, 222)
        expect('[ui] Settings')
        tap(225, 128)
        expect('[ui] Microphone')
        shot('microphone')
        tap(160, 222)
        expect("[ui] home")
        tap(39, 40)
        expect("[ui] Settings")
    assert device.status()["touch"]["conversions"] > 0
    print(f"Passed: {board}, {args.image}", flush=True)


if __name__ == "__main__":
    main()
