"""Exercise the Tk display and worker with real ArkOS binaries. Windows, Python 3.12."""
import argparse
import multiprocessing as mp
from pathlib import Path
import tempfile
import time
import tkinter as tk
from unittest.mock import patch

import device
from studio import Studio


def exercise(root, gui, out):
    def log():
        return gui.terminal.get('1.0', 'end')

    def wait(test, label, timeout=300):
        deadline = time.monotonic() + timeout
        while not test():
            root.update()
            if gui.closed:
                raise RuntimeError('Test window was closed')
            if time.monotonic() >= deadline or gui.power['text'].startswith(('Ошибка запуска','Startup failed')):
                raise RuntimeError(f'{label}: {gui.status}\n{log()}')
            time.sleep(.009)
        print(label, gui.status['virtual_ms'], gui.status['touch'], flush=True)

    def stable():
        return (gui.status and not gui.status['pending'] and not gui.status['touch']['down'] and
                gui.status['display']['idle_virtual_ms'] >= 90)

    def capture(name):
        if out:
            from PIL import ImageGrab
            root.update()
            out.mkdir(exist_ok=True, parents=True)
            ImageGrab.grab(window=root.winfo_id()).save(out / f'{name}.png')

    def event(name, x, y):
        left, top, _, _, scale = gui.rect
        gui.display.event_generate(name, x=left + x*scale, y=top + y*scale)

    def tap(x, y, drag=None, short=False):
        count = gui.status['touch']['contacts']
        event('<ButtonPress-3>' if short else '<ButtonPress-1>', x, y)
        if short:
            event('<ButtonRelease-3>', x, y)
        elif drag:
            def move():
                event('<B1-Motion>', *drag)
                root.after(90, event, '<ButtonRelease-1>', *drag)
            root.after(48, move)
        else:
            root.after(75, event, '<ButtonRelease-1>', x, y)
        wait(lambda: gui.status['touch']['contacts'] > count and stable(), f'tap {x},{y}')
        release = gui.status['virtual_ms']
        wait(lambda: gui.status['virtual_ms'] >= release + 30 and stable(), 'settled')
        assert not gui.pressed and gui.status['touch']['samples'] > 0

    wait(lambda: '[ui] home' in log() and stable(), 'cold boot')
    assert gui.frame[:2] == (320, 240) and any(gui.frame[2])
    original = gui.native
    capture('studio')
    home = gui.frame[2]
    tap(140, 10, drag=(140, 175))
    wait(lambda: '[ui] Notifications' in log() and stable(), 'notifications')
    assert gui.frame[2]!=home
    capture('studio-alerts')
    tap(140, 175, drag=(140, 20))
    assert gui.frame[2][:200*3]==home[:200*3]
    tap(299,222)
    wait(lambda: '[ui] Settings' in log() and stable(), 'Settings')
    tap(80,60)
    wait(lambda: '[ui] Wi-Fi' in log() and stable(), 'Wi-Fi')
    tap(160, 170, short=True)
    assert 26 <= gui.status['touch']['hold_ms'] <= 30
    tap(155,181)  # Hidden network keyboard
    gui.switch('sensor')
    gui.noise.delete(0, 'end')
    gui.noise.insert(0, '24')
    gui.apply_sensor()
    header = 320*40*3
    field = gui.frame[2][:header]
    capture('before-drag')
    tap(16, 88, drag=(96,88))
    capture('after-drag')
    assert gui.frame[2][:header] == field
    count = gui.status['touch']['contacts']
    gui.series()
    wait(lambda: gui.status['touch']['contacts'] == count + 8 and stable(), 'keyboard series')
    assert gui.frame[2][:header] != field
    assert gui.native is original
    for x, y in ((10, 10), (95, 58), (128, 42), (305, 200)):
        i = 3*(320*y+x)
        assert gui.native.get(x, y) == tuple(gui.frame[2][i:i+3])
        if gui.scaled:
            assert gui.scaled.get(2*x+1, 2*y) == gui.native.get(x, y)
    capture('studio-typing')
    with patch('studio.filedialog.asksaveasfilename', return_value=str(gui.state/'shot.png')):
        gui.save()
        assert (gui.state/'shot.png').read_bytes().startswith(b'\x89PNG')
    gui.switch('UART')
    count = log().count('[ui] home')
    gui.send('boot')
    wait(lambda: log().count('[ui] home') > count and stable(), 'BOOT')
    count = log().count('[ui] home')
    gui.reset()
    wait(lambda: log().count('[ui] home') > count and stable(), 'reset')
    if gui.rect[-1] == 2:
        gui.toggle_zoom()
    root.update()
    assert gui.rect[-1] == 1
    with patch('studio.filedialog.askopenfilename', return_value=str(device.IMAGES/'ArkOS-Minimal-ili9341-app.bin')):
        gui.open_image()
    wait(lambda: 'desktop: Minimal' in log() and stable() and gui.status['virtual_ms'] > 1200, 'load app')
    tap(160, 120)
    wait(lambda: 0.2 < gui.status['backlight']['brightness'] < .3, 'Minimal: PWM')
    gui.send('boot')
    wait(lambda: gui.status['backlight']['brightness'] > .95, 'Minimal: BOOT')
    assert len(list(gui.state.rglob('flash.bin'))) == 2
    print('GUI passed', flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', type=Path, help='optional screenshots (requires Pillow)')
    args = ap.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        root = tk.Tk()
        board = 'esp32-2432s028r'
        gui = Studio(root, device.bundled(board), board, Path(folder))
        try:
            exercise(root, gui, args.out)
        finally:
            gui.close()


if __name__ == '__main__':
    mp.freeze_support()
    main()
