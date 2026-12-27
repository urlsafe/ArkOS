"""Unpack the portable ZIP and verify the GUI using only its own window. Requires Pillow on Windows."""
import ctypes as C
from ctypes import wintypes as W
from pathlib import Path
import subprocess
import tempfile
import time
import zipfile

from PIL import Image, ImageGrab

ROOT = Path(__file__).resolve().parents[1]
USER = C.windll.user32
CALLBACK = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)


def windows(pid, parent=None):
    found = []

    @CALLBACK
    def visit(hwnd, _):
        owner = W.DWORD()
        USER.GetWindowThreadProcessId(hwnd, C.byref(owner))
        if owner.value == pid and USER.IsWindowVisible(hwnd):
            area = W.RECT()
            USER.GetClientRect(hwnd, C.byref(area))
            if area.right >= 440 and area.bottom >= 350:
                found.append((area.right*area.bottom, hwnd))
        return True

    if parent is None:
        USER.EnumWindows(visit, 0)
    else:
        USER.EnumChildWindows(parent, visit, 0)
    return [hwnd for _, hwnd in sorted(found)]


def locate(canvas, reference, width, height):
    # Look for a line of the LCD, then compare the full static region. Both
    # 1x and 2x should match QEMU pixels exactly, excluding the home clock.
    raw = canvas.tobytes()
    for scale in (1, 2):
        w, h = width*scale, height*scale
        patch = reference.crop((0, 0, width*2, height*2)).resize((w, h), Image.Resampling.NEAREST)
        row = patch.crop((0, 25*scale, w, 25*scale+1)).tobytes()
        pos = raw.find(row)
        while pos != -1:
            y, x = divmod(pos//3, canvas.width)
            y -= 25*scale
            if y >= 0 and canvas.crop((x,y,x+w,y+h)) == patch:
                return x, y, scale
            pos = raw.find(row, pos+len(row))


def right_click(window, canvas, x, y):
    # Tk on Windows derives button transitions from the live pointer state.
    # Posting WM_RBUTTONDOWN alone does not generate a Tk ButtonPress event.
    saved, target = W.POINT(), W.POINT(x, y)
    USER.WindowFromPoint.argtypes = [W.POINT]
    USER.WindowFromPoint.restype = W.HWND
    if not USER.GetCursorPos(C.byref(saved)) or not USER.ClientToScreen(canvas,C.byref(target)):
        raise C.WinError()
    USER.SetForegroundWindow(window)
    if USER.WindowFromPoint(target) != canvas:
        raise RuntimeError('The test requires an unobstructed Studio LCD')
    try:
        if not USER.SetCursorPos(target.x, target.y):
            raise C.WinError()
        current = W.POINT()
        if not USER.GetCursorPos(C.byref(current)) or USER.WindowFromPoint(current) != canvas:
            raise RuntimeError('Mouse left the test window')
        USER.mouse_event(0x0008,0,0,0,0)  # right down
        try:
            time.sleep(.08)
        finally:
            USER.mouse_event(0x0010,0,0,0,0)  # right up
    finally:
        USER.SetCursorPos(saved.x,saved.y)


def exercise(folder):
    exe = folder/'CYD-Studio/CYD-Studio.exe'
    images = list((exe.parent/'firmware').glob('*.bin'))
    assert len(images) == 13
    for image in images:
        assert image.read_bytes() == (ROOT/'dist'/image.name).read_bytes()
    state = folder/'test state'
    proc = subprocess.Popen([exe, '--state', state], cwd=folder)
    window = None
    try:
        for screen, width, height in [('home', 210, 185), ('settings', 320, 204)]:
            reference = Image.open(ROOT/'docs/screenshots'/(screen+'.png')).convert('RGB')
            deadline = time.monotonic()+300
            while time.monotonic() < deadline:
                if proc.poll() is not None:
                    raise RuntimeError(f'Unexpected exit: {proc.returncode}')
                tops = windows(proc.pid)
                if tops:
                    window = tops[-1]
                    children = windows(proc.pid, window)
                    if children:
                        canvas = children[0]
                        match = locate(ImageGrab.grab(window=canvas), reference, width, height)
                        if match:
                            print(f'PASS: portable app {screen} LCD, scale={match[2]}', flush=True)
                            break
                time.sleep(.4)
            else:
                raise TimeoutError(f'Waiting for {screen} in CYD-Studio.exe')
            if screen == 'home':
                x, y, scale = match
                right_click(window, canvas, x+299*scale, y+222*scale)
        assert len(list(state.rglob('flash.bin'))) == 1
    finally:
        if window:
            USER.PostMessageW(window, 0x10, 0, 0)  # WM_CLOSE
        try:
            proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
    assert proc.returncode == 0


if __name__ == '__main__':
    USER.SetProcessDPIAware()
    with tempfile.TemporaryDirectory(dir=ROOT/'.pio') as tmp:
        with zipfile.ZipFile(ROOT/'dist/CYD-Studio-win64.zip') as archive:
            archive.extractall(tmp)
        exercise(Path(tmp))
    print('PASS: extracted portable ZIP, 13 images, cold boot, right click, Settings and clean exit')
