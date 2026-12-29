"""Exercise EasyWave on both native panels, without Tk or a display server."""
import argparse
import ctypes as C
from pathlib import Path
from cydemu.machine import SUFFIX


def exercise(profile, out, core):
    stick = profile.startswith('stick')
    w, h = (240,135) if stick else (320,240)
    lib = C.CDLL(str(core.resolve()/(profile+SUFFIX)))
    frame = C.create_string_buffer(w*h*3)
    lib.preview_begin()
    now = 0
    def event(op=0,x=0,y=0):
        nonlocal now
        now += 30
        return lib.preview_input(op,x,y,now)
    def select():
        if stick: event(1)
        else:
            event(5,160,130)
            event(6,160,130)
    def move(n):
        for i in range(n): event(2 if stick else 11,155,125)
    def back():
        event(3 if stick else 9,140,110)
    def capture(name):
        event()
        assert lib.preview_frame(frame,len(frame))
        data=frame.raw
        assert max(data)>200 and min(data)<40 and data.count(b'\xff')<len(data)*.95
        if out:
            from PIL import Image
            out.mkdir(exist_ok=True,parents=True)
            Image.frombytes('RGB',(w,h),data).save(out/f'{profile}-{name}.png')
        return data[23*w*3:]
    home = capture('home')
    move(2)
    select()
    settings = capture('settings')
    assert home!=settings
    move(5)
    select()
    eng = capture('language')
    select()
    assert eng!=capture('language-ru')
    back()
    move(4)
    assert settings!=capture('settings-ru')
    select()
    select()
    event()
    networks = capture('networks')
    select()
    keyboard = capture('keyboard')
    assert keyboard!=networks
    if stick:
        select()
        select()
    else:
        event(5,25,85)
        event(6,25,85)
    masked = capture('masked')
    assert keyboard!=masked
    assert keyboard[50*w*3:]==masked[50*w*3:]
    for _ in range(4): back()
    ru = capture('home-ru')
    assert home!=ru and ru.count(b'\xff')>w*h//2
    print(profile, w, h, 'ENG/RUS, settings, Wi-Fi and masked input passed')


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',type=Path)
    parser.add_argument('--core',type=Path,default=Path(__file__).resolve().parent/'core')
    args = parser.parse_args()
    for name in ('wave','stick-wave'): exercise(name,args.out,args.core)
