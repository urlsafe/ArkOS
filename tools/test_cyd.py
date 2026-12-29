"""Smoke-test an ArkOS image on an isolated virtual CYD (Windows, cydemu)."""
import argparse
import hashlib
import json
import multiprocessing
import subprocess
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
    parser.add_argument('--calculator', action='store_true', help='seed a virtual NVS app slot and test Calculator offline')
    parser.add_argument('--safe', action='store_true', help='test Check bypass and SafeMod instead of starting the desktop')
    parser.add_argument('--headless', action='store_true', help='disable the desktop over SYA! and test BOOT and reconnection')
    parser.add_argument("--st7789", action="store_true")
    parser.add_argument("--e32r28t", action="store_true")
    parser.add_argument("--typing", action="store_true", help="compare fast and slow typing via the display")
    parser.add_argument('--smoke', action='store_true', help='only check boot, both swipes and Settings')
    parser.add_argument("--noise", type=int, default=0, help="XPT noise amplitude, requires the ArkOS emulator")
    parser.add_argument("--out", type=Path, default=Path(".pio/screenshots"))
    args = parser.parse_args()
    if args.headless and (not args.installer or args.safe or args.calculator or args.smoke):
        parser.error('--headless requires --installer alone')
    if args.calculator and (args.minimal or args.safe or args.smoke):
        parser.error('--calculator requires a full app-capable desktop scenario')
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
    from cydemu.flashimg import FlashChip, OFFLINE_MAC
    from cydemu.machine import Machine
    from cydemu.png import encode_png

    board = ("e32r28t" if args.e32r28t else "esp32-2432s028r") + ("-st7789" if args.st7789 else "")
    chip = FlashChip(Path(state))
    chip.ensure_efuse(OFFLINE_MAC)
    if not restart:
        chip.flash(args.image.resolve())
        if args.calculator:
            from cydemu.flashimg import parse_partitions
            part=next(p for p in parse_partitions(chip.read()[0x8000:0x9000]) if p['name']=='desks')
            root=Path(state)
            source=Path(__file__).resolve().parents[1]/'apps/calculator.apa'
            (root/'calc.apa').write_bytes(source.read_bytes())
            (root/'apps.csv').write_text('key,type,encoding,value\narkapps,namespace,,\napp0,file,binary,calc.apa\n',encoding='ascii')
            subprocess.run([sys.executable,'-m','esp_idf_nvs_partition_gen','generate','apps.csv','desks.bin',hex(part['size'])],
                           cwd=root,check=True)
            chip.write_at(part['offset'],(root/'desks.bin').read_bytes(),'desks')
    # A small translation cache keeps the test usable alongside a compiler.
    device = Machine(get_board(board), chip.path, chip.efuse_path, extra_args=['-accel','tcg,tb-size=32'])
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
                if b'Guru Meditation Error' in serial:
                    for _ in range(60):
                        trace=device.uart_read()
                        if trace: print(trace.decode(errors='replace'),end='',flush=True)
                        if b'Backtrace:' in trace: break
                        time.sleep(.02)
                    raise AssertionError('guest panic')
                assert not any(marker in serial for marker in (b'[boot] Panic', b'[boot] Kernel error')), 'guest startup failure'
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

    def send(text,reply):
        cmd=(text+'\n').encode('ascii')
        assert device.uart_write(cmd)==len(cmd)
        # Compiling a package and committing the NVS blob may take many
        # host seconds under TCG. Keep both guest and wall-clock bounds.
        started_ms=device.virtual_ms()
        def received(status):
            if reply.encode() in serial: return True
            if b'SYA:ERR ' in serial or status['virtual_ms']-started_ms>=9000:
                raise AssertionError((reply,serial[-256:]))
            return False
        until(received,reply,180)
        del serial[:serial.index(reply.encode())+len(reply)]

    def shot(name, settle=32):
        until(lambda s: s["display"]["idle_virtual_ms"] >= settle, name)
        w, h, rgb = device.frame()
        assert (w, h) == (320, 240) and any(rgb), name
        (args.out / (name + ".png")).write_bytes(encode_png(w, h, rgb, 2))
        return rgb

    def swipe(y, end):
        before = device.status()['display']['pixels_written']
        device.touch_event(0, True, 155, y)
        device.touch_event(32, True, 155, (y + end)//2)
        device.touch_event(64, True, 155, end)
        device.touch_event(96, False)
        advance(116)
        until(lambda s: s['display']['pixels_written']>before and s['display']['idle_virtual_ms']>=32,
              'swipe redraw')
        pixels = device.status()['display']['pixels_written'] - before
        print(f'Swipe: {pixels} pixels', flush=True)

    def shade(name, original):
        swipe(10, 175)
        expect('[ui] Notifications')
        assert shot(name+'-alerts') != original
        swipe(185, 24)
        restored=shot(name+'-restored')
        # The clock may advance across a minute boundary during the gesture.
        for y in range(12,84):
            i=320*y*3
            assert restored[i:i+210*3]==original[i:i+210*3], name

    def tap(x, y, *, wait_draw=False):
        before = device.status()
        if hasattr(device, 'touch_series'):
            device.touch_series([(x,y)], 55, 80)
        else:
            device.touch_event(0, True, x, y)
            device.touch_event(55, False)
        advance(78)
        if wait_draw:
            # Reading the NVS blob and compiling Lua can outlast the tap. The
            # previously idle Home frame is not the first frame of the app.
            until(lambda s: s['display']['pixels_written'] > before['display']['pixels_written'],
                  f'first redraw at {x},{y}')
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

    def calculator(name):
        if not args.calculator: return
        tap(110,40,wait_draw=True)
        initial=shot(name+'-calculator')
        if args.installer:
            # The title and keypad must survive a desktop change and a cold boot.
            reference=Path(state)/'calculator.rgb'
            if name=='ma': reference.write_bytes(initial)
            else: assert initial==reference.read_bytes(), 'Calculator language changed'
        tap(120,148)  # 5
        five=shot(name+'-five')
        assert five!=initial
        tap(40,76)  # C
        assert shot(name+'-cleared')==initial
        for x,y in [(120,184),(280,184),(200,184),(280,220)]: tap(x,y)  # 2 + 3 =
        assert shot(name+'-result')==five
        shade(name+'-calc',five)
        assert device.frame()[2]==five
        tap(290,17)
        assert shot(name+'-back')!=five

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
        commands=b'ARK:BEGIN\nSYA:hello\n'
        assert device.uart_write(commands)==len(commands)
        advance(3500)  # include three idle-hook samples
        assert all(s not in serial for s in (b'ARK:READY',b'SYA:',b'[status]',b'[ui]'))
        print('Passed: triple BOOT, double BOOT and isolated SafeMod')
        return
    if args.installer:
        expect(f'[ark] ArkOS {version}, desktop: ArkOS-Installer')
        if not restart:
            expect('[boot] hi')
            hi=shot('hi')
            expect('[boot] Setting Aurora')
            assert set(hi)=={0,255} and shot('first-setup')!=hi
        if args.headless:
            if not restart:
                expect('[installer] menu')
                expect('SYA:BEACON ArkOS/1')
                send('SYA:hello','SYA:OK ArkOS/1')
                send('SYA:manage','SYA:OK USB management')
                send('SYA:set desktop off','SYA:OK Saved')
                return
            expect('[boot] No Desk selected')
            shot('no-desk')
            boot_button()
            expect('[boot] Searching for SYA!')
            shot('search')
            expect('[boot] SYA! not found')
            shot('missing')
            expect('SYA:BEACON ArkOS/1')
            for attempt in range(2):
                send('SYA:hello','SYA:OK ArkOS/1')
                shot('connected')
                advance(3100)
                assert not any(device.frame()[2]) and device.status()['backlight']['brightness']==0
                send('SYA:tree','SYA:ITEM /system/mode=headless')
                expect('SYA:OK tree')
                if not attempt: expect('[boot] SYA! not found')
            send('SYA:set desktop on','SYA:OK Saved')
            print('Passed: No Desk, BOOT search, timeout, black screen and SYA! reconnection')
            return
        expect('[installer] menu')
        if restart:
            expect('[ui] splash')
            expect('[installer] starting aurora')
            expect('[ui] home')
            shot('offline-reboot')
            calculator('reboot')
            return
        shot('installer')
        tap(100,51)
        expect('[installer] starting easywave')
        shot('easywave')
        boot_button()
        boot_button()
        expect('[installer] menu')
        tap(100,156)
        expect('[installer] Wi-Fi')
        networks=shot('setup')
        tap(155,60)
        assert shot('network-key')!=networks, 'selecting a network did not open the password field'
        tap(30,20)
        assert shot('networks-back')==networks
        tap(40,220)
        expect('[installer] menu')
        tap(100,86)
        expect('[ui] home')
        expect('[installer] starting minimalaurora')
        if args.calculator:
            tap(299,222)
            expect('[ui] Settings')
            tap(235,145)
            expect('[ui] Appearance')
            english=shot('en-appearance')[:320*190*3]
            tap(250,66,wait_draw=True)
            assert shot('ru-appearance')[:320*190*3]!=english
            tap(295,18)
            expect('[ui] Settings')
            shot('ru-settings')
            tap(160,222)
            expect('[ui] home')
        shade('ma',shot('minimal-aurora'))
        calculator('ma')
        def reopen():
            tap(299,222)
            expect('[ui] Settings')
            tap(229,182)
            expect('[installer] menu')
            advance(50)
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
        shade('aurora',shot('aurora'))
        calculator('aurora')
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
            send('SYA:hello','SYA:OK ArkOS/1')
            send('SYA:tree','SYA:OK tree')
            send('SYA:manage','SYA:OK USB management')
            app=(Path(__file__).resolve().parents[1]/'apps/calculator.apa').read_bytes()
            send('SYA:begin apa '+str(len(app)),'SYA:OK ready')
            for i in range(0,len(app),64):
                chunk=app[i:i+64]
                send('SYA:data '+chunk.hex(),'SYA:OK '+str(i+len(chunk)))
            send('SYA:end '+hashlib.sha256(app).hexdigest(),'SYA:OK Saved')
            send('SYA:tree','SYA:ITEM /arkapps/app0=calculator')
            expect('SYA:OK tree')
            send('SYA:check','SYA:OK Checked')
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
        shade('home',home)
        calculator('native')
        tap(299, 222)
        expect("[ui] Settings")
        shot("settings")
        if args.smoke:
            print(f'Passed smoke: {board}, {args.image}', flush=True)
            return
        tap(74, 145)
        expect('[ui] Time & weather')
        shot('weather')
        tap(296, 20)
        expect('[ui] Settings')
        tap(220, 145)
        expect('[ui] Appearance')
        appearance=shot('appearance')
        tap(100, 64)
        assert shot('theme')!=appearance
        tap(296, 20)
        expect('[ui] Settings')
        tap(76, 182)
        expect('[ui] About')
        shot('about')
        tap(296, 20)
        expect('[ui] Settings')
        tap(80, 60)
        expect("[ui] Wi-Fi")
        wifi = shot("wifi")
        tap(160, 170)
        networks=shot('networks')
        tap(155,60)
        direct=shot('network-key')
        tap(30,20)
        assert shot('networks-back')[:320*204*3]==networks[:320*204*3] and networks!=direct
        tap(155,181)  # hidden SSID; QEMU has no physical radio
        keyboard = shot("keyboard")
        assert keyboard != wifi
        if args.typing:
            shade('keyboard',keyboard)
            assert device.frame()[2][:320*204*3]==keyboard[:320*204*3]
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
            assert crop(key,*rect)==crop(direct,*rect), 'selecting a network should skip SSID entry'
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
        tap(299, 222)
        expect('[ui] Settings')
        tap(229, 62)
        expect("[ui] Bluetooth")
        shot("bluetooth")
        tap(21, 222)
        expect('[ui] Apps')
        menu=shot('menu')
        tap(55, 57)
        offline=shot('arkstore-offline')
        assert offline!=menu
        tap(296,20)
        expect('[ui] home')
        tap(299,222)
        expect('[ui] Settings')
        tap(65,104)
        expect('[ui] Speaker')
        level = shot('speaker')
        tap(265, 168)
        assert device.frame()[2][:320*135*3] != level[:320*135*3]
        tap(50, 168)
        assert device.frame()[2][:320*135*3] == level[:320*135*3]
        tap(299, 222)
        expect('[ui] Settings')
        tap(225, 105)
        expect('[ui] Microphone')
        shot('microphone')
        tap(160, 222)
        expect("[ui] home")
        tap(39, 40)
        assert shot('shortcut-offline')==offline
    assert device.status()["touch"]["conversions"] > 0
    print(f"Passed: {board}, {args.image}", flush=True)


if __name__ == "__main__":
    main()
