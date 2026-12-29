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
            if time.monotonic()>deadline or gui.power['text'].startswith(('Ошибка','Startup failed')):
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
        if board.endswith('wave'):
            assert (w,h)==((240,135) if gui.stick else (320,240)) and len(set(rgb))>=4
            capture(board)
            continue  # dedicated keyboard and carousel scenarios in test_wave.py
        assert (w,h)==((240,135) if gui.stick else (320,240)) and len(set(rgb))>8
        assert gui.sim_page.winfo_ismapped() and not gui.tab_row.winfo_ismapped()
        x,y,_,_,s=gui.rect
        capture(board)
        if gui.stick:
            mid=y+h*s//2
            def a(hold=False): press(x-30,mid-32,3 if hold else 1)
            def b(hold=False): press(x-30,mid+32,3 if hold else 1)
            b(); a()  # Settings
            capture(board+'-settings')
            settings=gui.frame[2][240*20*3:240*114*3]
            b(True); b(True); a(); b(True)  # Appearance → Language
            english=gui.frame[2][240*20*3:240*114*3]
            a(); capture(board+'-ru-appearance')
            assert gui.frame[2][240*20*3:240*114*3]!=english
            a(); assert gui.frame[2][240*20*3:240*114*3]==english
            a(True)
            assert gui.frame[2][240*20*3:240*114*3]==settings
            a(); a()  # Wi-Fi → available networks
            capture(board+'-keys')
            for _ in range(3): a(True)  # Networks → Wi-Fi → Settings → Home
            assert gui.frame[2][240*80*3:]==rgb[240*80*3:]
            b(); b(); a()  # Alerts
            capture(board+'-alerts')
            a(); b(True); a()  # Settings
            b(True); b(True); a(); b(True); a(); a(True)
            assert gui.frame[2][240*20*3:240*114*3]!=settings
            capture(board+'-ru-settings')
            a(); a()  # Wi-Fi → networks
            a()  # Ark Lab → password
            b(True); a(); b(True); a()  # Join
            wait(lambda: gui.status['flags'] & 1)
            a(True); a(True); b(True); a()  # Settings → Home → ArkStore
            def catalog_ready():
                # First button is selected, and the second is the Home button.
                pos=3*(240*44+9)
                return gui.frame[2][pos:pos+3]!=gui.frame[2][0:3]
            wait(catalog_ready)
            capture(board+'-store')
            a(); b(); a(); wait(lambda: gui.status['flags'] & 8)
            a(True); b(); a()  # installed shortcut, then Calculator
            capture(board+'-calculator')
            before=gui.frame
            b(); b(True)
            assert gui.frame==before
            a(True)
        else:
            def swipe(start,end):
                before = gui.frame
                for action,cy in [('<ButtonPress-1>',start),('<B1-Motion>',end),('<ButtonRelease-1>',end)]:
                    gui.display.event_generate(action,x=x+155*s,y=y+cy*s)
                wait(lambda: gui.frame!=before)
            swipe(10,175)
            capture(board+'-alerts')
            swipe(175,10)
            assert gui.frame[2][:320*40*3]==rgb[:320*40*3]
            press(x+299*s,y+222*s,3)
            capture(board+'-settings')
            settings=gui.frame[2][:320*200*3]
            press(x+240*s,y+144*s)
            english=gui.frame[2][:320*190*3]
            press(x+250*s,y+66*s)
            assert gui.frame[2][:320*190*3]!=english
            capture(board+'-ru-appearance')
            press(x+250*s,y+66*s)
            assert gui.frame[2][:320*190*3]==english
            press(x+250*s,y+66*s)
            press(x+295*s,y+18*s)
            assert gui.frame[2][:320*200*3]!=settings
            capture(board+'-ru-settings')
            press(x+80*s,y+60*s)
            press(x+160*s,y+170*s)
            capture(board+'-keys')
            press(x+160*s,y+60*s)
            press(x+288*s,y+184*s)
            wait(lambda: gui.status['flags'] & 1)
            press(x+160*s,y+222*s)
            press(x+39*s,y+40*s)
            # Wait for the first catalog button, not the transient network status.
            def pixel(cx,cy):
                pos=(320*cy+cx)*3
                return gui.frame[2][pos:pos+3]
            wait(lambda: pixel(18,52)!=pixel(2,52))
            press(x+45*s,y+57*s)
            press(x+62*s,y+90*s)
            wait(lambda: gui.status['flags'] & 8)
            press(x+296*s,y+20*s)
            press(x+110*s,y+40*s)
            for cx,cy in [(120,184),(280,184),(200,184),(280,220)]:
                press(x+cx*s,y+cy*s)
            result=gui.frame
            capture(board+'-calculator')
            swipe(10,175); swipe(175,10)
            assert gui.frame==result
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
