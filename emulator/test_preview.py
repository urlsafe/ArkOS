"""Use the Studio selector, board buttons and touch screen with the three native MA builds."""
from pathlib import Path
import argparse
import tempfile
import time
import tkinter as tk

import device
import preview
from studio import Studio


def exercise(gui, out):
    root = gui.root

    def wait(check):
        deadline = time.monotonic()+25
        while not check():
            root.update()
            if time.monotonic()>deadline or 'Ошибка' in gui.power['text']:
                raise RuntimeError(gui.board + ': ' + gui.terminal.get('1.0','end'))
            time.sleep(.01)
        root.update()

    def choose(board):
        gui.combo.current(list(device.BOARDS.values()).index(board))
        gui.combo.event_generate('<<ComboboxSelected>>')
        wait(lambda: gui.board==board and gui.frame)

    def capture(name):
        if out:
            from PIL import ImageGrab
            out.mkdir(exist_ok=True,parents=True)
            ImageGrab.grab(window=root.winfo_id()).save(out/(name+'.png'))

    def press(x,y,button=1):
        before=gui.frame
        gui.display.event_generate(f'<ButtonPress-{button}>',x=x,y=y)
        gui.display.event_generate(f'<ButtonRelease-{button}>',x=x,y=y)
        wait(lambda: gui.frame!=before)

    for board in preview.PROFILES:
        choose(board)
        w,h,rgb = gui.frame
        assert (w,h)==((240,135) if gui.stick else (320,240)) and len(set(rgb))>8
        assert gui.sim_page.winfo_ismapped() and not gui.tab_row.winfo_ismapped()
        x,y,_,_,s=gui.rect
        capture(board)
        if gui.stick:
            mid=y+h*s//2
            press(x-30,mid+32)    # B moves the selection
            press(x-30,mid-32)    # A opens Settings
            capture(board+'-settings')
            press(x-30,mid-32)    # Wi-Fi
            press(x-30,mid-32)    # SSID
            capture(board+'-keys')
            press(x-30,mid-32,3)  # long A
            assert gui.frame[2][240*80*3:]==rgb[240*80*3:]
        else:
            press(x+109*s,y+40*s,3)
            press(x+160*s,y+170*s)
            capture(board+'-keys')
            press(x+16*s,y+88*s)
            press(x+288*s,y+184*s)
            press(x+288*s,y+184*s)
            wait(lambda: gui.status['flags'] & 1)
            press(x+299*s,y+222*s)
            capture(board+'-settings')
        print('PASS:',board,w,h,flush=True)
    assert not list(gui.state.rglob('flash.bin'))
    gui.image=gui.state/'absent.bin'
    gui.combo.current(0)
    gui.combo.event_generate('<<ComboboxSelected>>')
    root.update()
    assert gui.tab_row.winfo_ismapped() and not gui.sim_page.winfo_ismapped()


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out',type=Path)
    args=ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        app=Studio(tk.Tk(),device.bundled('esp32-2432s028r'),'stickc-plus2',Path(tmp))
        try:
            exercise(app,args.out)
        finally:
            app.close()
