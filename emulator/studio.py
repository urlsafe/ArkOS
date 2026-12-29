"""CYD Studio. SPDX-License-Identifier: GPL-2.0-or-later"""
import sys
import argparse
import codecs
import ctypes
import multiprocessing as mp
from pathlib import Path
import time
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

import device
from ark_locale import SD_NOTICE, tr
import preview
from cydemu.boards import get_board
from cydemu.png import encode_png


BG, PANEL, CARD = '#000000', '#0c0c0c', '#1b1b1b'
LINE, TEXT, DIM = '#303030', '#f5f5f5', '#aaaaaa'
MINT, INK, GOLD = '#ffffff', '#000000', '#d4d4d4'
FONT, MONO = 'Segoe UI', 'Consolas'
if sys.platform!='win32': FONT, MONO = ('Helvetica', 'Menlo') if sys.platform=='darwin' else ('DejaVu Sans','DejaVu Sans Mono')
SOURCE = device.BASE/'source' if device.PORTABLE else device.HERE.parent


def wordmark(parent):
    # Use the website's block lettering, including its half cells, at integer scale.
    rows = (SOURCE/'docs/site/wordmark.txt').read_text('utf8').splitlines()
    cells = {'█': (0,0,4,8), '▄': (0,4,4,8), '▌': (0,0,2,8), '▐': (2,0,4,8)}
    canvas = tk.Canvas(parent, bg=BG, width=4*max(map(len,rows)), height=36, highlightthickness=0)
    for j, row in enumerate(rows):
        for i, c in enumerate(row):
            if c in cells:
                x,y = 4*i, 8*j-4
                l,t,r,b = cells[c]
                canvas.create_rectangle(x+l,y+t,x+r,y+b,outline='',fill=TEXT)
    return canvas


def label(parent, text, size=14, fg=TEXT, face=FONT, weight='normal', **kw):
    return tk.Label(parent, text=text, font=(face, -size, weight), bg=parent['bg'], fg=fg,
                    bd=0, padx=0, pady=0, **kw)


def button(parent, text, action, accent=False):
    bg, fg = (MINT, INK) if accent else (CARD, TEXT)
    b = tk.Button(parent, text=text, command=action, bg=bg, fg=fg, activebackground='#d4d4d4' if accent else LINE,
                  activeforeground=fg, relief='flat', bd=0, highlightthickness=0, cursor='hand2',
                  font=('Segoe UI Semibold', -14), padx=13, pady=7)
    b.bind('<Enter>', lambda _: b.configure(bg=b['activebackground']))
    b.bind('<Leave>', lambda _: b.configure(bg=bg))
    return b


def entry(parent, width):
    return tk.Entry(parent, width=width, font=(MONO, -15), bg=BG, fg=TEXT, insertbackground=MINT,
                    highlightthickness=1, highlightbackground=LINE, highlightcolor=MINT, relief='flat', bd=5)


def row(parent, pady=0):
    f = tk.Frame(parent, bg=parent['bg'])
    f.pack(fill='x', pady=pady)
    return f


class Studio:
    def __init__(self, root, image, board, state=device.STATE, wifi=False):
        self.root, self.state, self.wifi = root, state, wifi
        self.image, self.board = image, board
        self.last_cyd = board if board not in preview.PROFILES else 'esp32-2432s028r'
        self.worker = self.conn = None
        self.frame = self.status = None
        self.native = self.scaled = None
        self.closed = False
        self.ready = self.waiting = self.pressed = False
        self.notice_until = 0
        self.compact = root.winfo_screenheight() < 780
        self.zoom = 2 if root.winfo_screenwidth() >= 1060 and root.winfo_screenheight() >= 710 else 1
        self.rect = None
        self.position = ''
        self.decoder = codecs.getincrementaldecoder('utf-8')('replace')
        root.title('ArkOS   /   CYD Studio')
        self.font_path = str(SOURCE/'tools/fonts/Poppins-SemiBold.ttf')
        self.font_loaded = sys.platform=='win32' and ctypes.windll.gdi32.AddFontResourceExW(self.font_path, 0x10, None)
        root.configure(bg=BG)
        root.geometry(f'{min(1180,root.winfo_screenwidth()-30)}x{min(752,root.winfo_screenheight()-86)}')
        root.minsize(870, 595 if self.compact else 685)
        root.protocol('WM_DELETE_WINDOW', self.close)
        self.toolbar()
        self.body()
        self.configure_sensor()
        self.switch('signals')
        root.bind('<F2>', lambda e: self.send('boot'))
        root.bind('<F5>', lambda e: self.reset())
        for key,code in [('a',1),('b',2),('A',3),('B',4)]:
            root.bind(f'<KeyPress-{key}>', lambda e,n=code: self.stick_button(n))
        root.bind('<Control-o>', lambda e: self.open_image())
        root.bind('<Control-s>', lambda e: self.save())
        root.bind('<FocusOut>', self.focus_out)
        root.after(40, self.start)
        root.after(60, self.receive)

    @property
    def simulated(self): return self.board in preview.PROFILES

    @property
    def stick(self): return self.board.startswith('stick')

    def stick_button(self,code):
        if self.stick: self.send('button',code)

    def toolbar(self):
        top = tk.Frame(self.root, bg=BG, height=58 if self.compact else 76)
        top.pack(fill='x')
        top.pack_propagate(False)
        wordmark(top).pack(side='left', padx=(20, 13))
        label(top, '/', 22, '#595959', MONO).pack(side='left',padx=(0,12))
        label(top, 'CYD Studio', 21, face='Poppins SemiBold' if self.font_loaded else 'Segoe UI Semibold').pack(side='left')
        tk.Frame(top, bg=LINE, width=1).pack(side='left', fill='y', padx=18, pady=17)
        info = tk.Frame(top, bg=BG)
        self.file = label(info, '', 14, TEXT, MONO, anchor='w')
        self.file.pack(anchor='w')
        self.power = label(info, '', 13, DIM, anchor='w')
        self.power.pack(anchor='w')
        button(top, tr('Open .bin', 'Открыть .bin'), self.open_image, True).pack(side='right', padx=(12, 20))
        sty = ttk.Style()
        sty.theme_use('clam')
        self.root.option_add('*TCombobox*Listbox.background', CARD)
        self.root.option_add('*TCombobox*Listbox.foreground', TEXT)
        self.root.option_add('*TCombobox*Listbox.selectBackground', TEXT)
        self.root.option_add('*TCombobox*Listbox.selectForeground', BG)
        sty.configure('TCombobox', fieldbackground=CARD, foreground=TEXT, background=CARD,
                      arrowcolor=MINT, padding=7, bordercolor=LINE, lightcolor=CARD, darkcolor=CARD)
        sty.map('TCombobox', fieldbackground=[('readonly', CARD)], foreground=[('readonly', TEXT)],
                selectbackground=[('readonly', CARD)], selectforeground=[('readonly', TEXT)])
        self.combo = ttk.Combobox(top, state='readonly', font=(MONO, -14), width=30, values=list(device.BOARDS))
        self.combo.pack(side='right')
        self.combo.bind('<<ComboboxSelected>>', self.change_board)
        # Let the filename truncate on narrow screens before it crowds the controls.
        info.pack(side='left', expand=True, fill='x', padx=(0, 10))
        info.bind('<Configure>', self.filename)
        tk.Frame(self.root, bg=LINE, height=1).pack(fill='x')

    def body(self):
        side = tk.Frame(self.root, bg=PANEL, width=334)
        side.pack(side='right', fill='y')
        side.pack_propagate(False)
        tk.Frame(self.root, bg=LINE, width=1).pack(side='right',fill='y')
        tabs = self.tab_row = row(side, (3 if self.compact else 12, 2))
        self.pages, self.tabs = {}, {}
        for name, title in [('signals', tr('Signals', 'Сигналы')), ('sensor', tr('Touch', 'Сенсор')), ('UART', 'UART')]:
            b = tk.Button(tabs, text=title, bg=PANEL, fg=DIM, activebackground=PANEL, activeforeground=TEXT,
                          command=lambda n=name: self.switch(n), bd=0, pady=9, cursor='hand2', font=(FONT,-15,'bold'))
            b.pack(side='left', expand=True, fill='x')
            self.tabs[name] = b
            self.pages[name] = tk.Frame(side, bg=PANEL)
        self.tab_rule = tk.Frame(side, bg=LINE, height=1)
        self.tab_rule.pack(fill='x')
        self.signals(self.pages['signals'])
        self.sensor(self.pages['sensor'])
        self.console(self.pages['UART'])
        self.sim_page = tk.Frame(side,bg=PANEL)
        self.sim_name = label(self.sim_page,'',21,MINT,weight='bold')
        self.sim_name.pack(anchor='w',pady=(20,4))
        label(self.sim_page,tr('ArkOS   /   UI SIMULATION', 'ArkOS   /   СИМУЛЯЦИЯ ИНТЕРФЕЙСА'),14,GOLD,MONO).pack(anchor='w')
        self.help = label(self.sim_page,'',15,TEXT,wraplength=292,justify='left')
        self.help.pack(anchor='w',pady=(20,12))
        self.pad = tk.Frame(self.sim_page,bg=PANEL)
        for i,caption in enumerate((tr('A    Select', 'A    Выбрать'),tr('B    Next', 'B    Вперёд'),tr('⇧ A    Back / Home', '⇧ A    Назад / Домой'),tr('⇧ B    Previous item', '⇧ B    Назад по списку')),1):
            button(self.pad,caption,lambda n=i: self.stick_button(n),i==1).pack(fill='x',pady=3)
        self.sim_state = label(self.sim_page,'',14,MINT,MONO,justify='left')
        self.sim_state.pack(anchor='w',pady=(15,8))
        label(self.sim_page,tr('Radios, weather and audio are simulated. Select Ark Lab in Wi-Fi settings and tap Join to try Calculator in the local ArkStore.', 'Связь, погода и звук имитируются. Чтобы попробовать калькулятор из ArkStore, откройте настройки Wi-Fi и подключитесь к Ark Lab без пароля.'),
              14,DIM,wraplength=287,justify='left').pack(anchor='w',pady=6)
        tool = tk.Frame(self.root, bg=BG)
        tool.pack(side='bottom', fill='x', pady=10 if self.compact else 15, padx=20)
        tk.Frame(self.root,bg=LINE,height=1).pack(side='bottom',fill='x')
        self.zoom_btn = button(tool, f'LCD   {self.zoom}×', self.toggle_zoom)
        self.zoom_btn.pack(side='left')
        button(tool, tr('Save PNG', 'Снимок PNG'), self.save).pack(side='left', padx=8)
        button(tool, tr('EN  /  Reset', 'EN  /  Сброс'), self.reset).pack(side='right')
        self.boot_btn = button(tool, 'BOOT', lambda: self.send('boot'))
        self.boot_btn.pack(side='right', padx=8)
        self.cursor = label(tool, tr('RMB 28ms', 'ПКМ 28мс'), 13, DIM, MONO)
        self.cursor.pack(expand=True, fill='both')
        self.display = tk.Canvas(self.root, bg=BG, highlightthickness=0)
        self.display.pack(fill='both', expand=True)
        self.display.bind('<Configure>', lambda e: self.draw_board())
        self.display.bind('<ButtonPress-1>', lambda e: self.pointer('down', e))
        self.display.bind('<ButtonPress-3>', self.short_click)
        self.display.bind('<B1-Motion>', lambda e: self.pointer('move', e))
        self.display.bind('<Motion>', self.hover)
        self.display.bind('<Leave>', lambda _: self.cursor.config(text='A / B' if self.stick else tr('RMB 28ms', 'ПКМ 28мс')))
        self.display.bind('<ButtonRelease-1>', lambda e: self.pointer('up', e))

    def signals(self, page):
        self.values = {}
        for heading, fields in [
                ('ESP32   /   XTENSA', [tr('Board time', 'Время платы'), tr('Speed', 'Скорость'), 'RGB LED', 'UART0']),
                (tr('DISPLAY   /   SPI', 'ДИСПЛЕЙ   /   SPI'), [tr('Panel', 'Матрица'), tr('Backlight', 'Подсветка'), tr('Pixels', 'Пиксели'), tr('TFT data', 'Данные TFT')]),
                ('XPT2046   /   GPIO 36', [tr('Touches', 'Касания'), tr('Hold time', 'Удержание'), tr('ADC samples', 'Отсчёты АЦП'), tr('Until LCD write', 'До записи LCD')])]:
            label(page, heading, 13, MINT, MONO, 'bold').pack(anchor='w', pady=(7 if self.compact else 17, 5))
            for field in fields:
                f = row(page, 0 if self.compact else 2)
                label(f, field, 14, DIM).pack(side='left')
                v = self.values[field] = label(f, '—', 15, TEXT, MONO)
                v.pack(side='right')
        label(page, tr('Measures the time from release until the firmware writes its first pixel.', 'После отпускания измеряется время до первого пикселя, записанного прошивкой.'),
              13, DIM, wraplength=287, justify='left').pack(anchor='w', pady=14)
        button(page, tr('Power cycle', 'Перезапустить питание'), self.start).pack(fill='x')

    def sensor(self, page):
        label(page, tr('CALIBRATION   /   12 BIT', 'КАЛИБРОВКА   /   12 БИТ'), 13, MINT, MONO, 'bold').pack(anchor='w', pady=(6 if self.compact else 16, 5))
        self.fields = []
        for name in ('X  ·  0x90', 'Y  ·  0xD0', 'Z1  /  Z2'):
            f = row(page, 1 if self.compact else 3)
            label(f, name, 14, DIM, MONO).pack(side='left')
            hi, lo = entry(f, 6), entry(f, 6)
            hi.pack(side='right')
            lo.pack(side='right', padx=8)
            self.fields.extend([lo, hi])
        f = row(page, (5, 7))
        label(f, tr('ADC noise ± (0–512)', 'Шум АЦП ± (0–512)'), 14, DIM).pack(side='left')
        self.noise = entry(f, 6)
        self.noise.pack(side='right')
        f = row(page)
        button(f, tr('Defaults', 'По умолчанию'), self.configure_sensor).pack(side='left')
        button(f, tr('Apply', 'Применить'), self.apply_sensor, True).pack(side='right')
        self.timed = tk.BooleanVar(value=True)
        tk.Checkbutton(page, text=tr('Preserve click duration', 'Сохранять длительность клика'), font=(FONT, -14), bg=PANEL, fg=TEXT,
                       activebackground=PANEL, activeforeground=MINT, selectcolor=BG, variable=self.timed,
                       bd=0, padx=0).pack(anchor='w', pady=(12, 6))
        label(page, 'GPIO 34   /   ADC1', 13, MINT, MONO, 'bold').pack(anchor='w', pady=(8, 0))
        self.voltage = tk.Scale(page, from_=0, to=3300, orient='horizontal', showvalue=True, resolution=10,
                                font=(MONO, -13), bg=PANEL, fg=TEXT, troughcolor=BG, activebackground=MINT,
                                bd=0, highlightthickness=0, command=lambda mv: self.send('adc', int(mv)))
        self.voltage.pack(fill='x')
        self.adc_label = label(page, '', 13, DIM)
        self.adc_label.pack(anchor='w')
        label(page, tr('ARKOS KEYBOARD TEST', 'ТЕСТ КЛАВИАТУРЫ ARKOS'), 13, MINT, MONO, 'bold').pack(anchor='w', pady=(6 if self.compact else 18, 4))
        label(page, tr('Settings → Wi-Fi → Connect → Hidden. Eight taps: 42 ms down, 20 ms apart.', 'Откройте ввод скрытой сети Wi-Fi. Серия из 8 касаний: 42 мс нажатие, 20 мс пауза.'),
              13, DIM, wraplength=285, justify='left').pack(anchor='w', pady=(0, 9))
        button(page, tr('Type qwertyui', 'Набрать qwertyui'), self.series).pack(fill='x')

    def console(self, page):
        f = row(page, (12, 9))
        self.baud = label(f, 'UART0', 14, MINT, MONO)
        self.baud.pack(side='left')
        button(f, tr('Clear', 'Очистить'), lambda: self.log('', clear=True)).pack(side='right')
        f = tk.Frame(page, bg=PANEL)
        f.pack(side='bottom', fill='x', pady=(12, 0))
        button(f, tr('Send', 'Отправить'), self.transmit).pack(side='right', padx=(7, 0))
        self.tx = entry(f, 12)
        self.tx.pack(fill='x', expand=True)
        self.tx.bind('<Return>', lambda e: self.transmit())
        self.terminal = tk.Text(page, bg=BG, fg=TEXT, state='disabled', wrap='char',
                                font=(MONO,-13), padx=8, pady=8, bd=0, height=5, width=10)
        self.terminal.pack(fill='both', expand=True)

    def switch(self, name):
        self.sim_page.pack_forget()
        for n, page in self.pages.items():
            page.pack_forget()
            self.tabs[n].config(fg=MINT if n == name else DIM, bg=CARD if n == name else PANEL)
        self.pages[name].pack(fill='both', expand=True, padx=19, pady=(0, 17))

    def configure_sensor(self):
        if self.simulated: return
        board = get_board(self.board)
        t = board['touch']
        settings = [t['ch90']['at0'], t['ch90']['at_max'], t['chD0']['at_max'], t['chD0']['at0'], t['z1'], t['z2'], 0]
        for widget, value in zip(self.fields + [self.noise], settings):
            widget.delete(0, 'end')
            widget.insert(0, str(value))
        self.adc_label.config(text=tr('Divided battery voltage, mV', 'Батарея после делителя, мВ') if 'battery' in board['adc'] else tr('Photoresistor, mV', 'Фоторезистор, мВ'))
        self.voltage.set(2060 if 'battery' in board['adc'] else 600)
        self.apply_sensor()

    def apply_sensor(self):
        try:
            values = [int(f.get()) for f in self.fields]
            x0,x1,y0,y1,z1,z2 = values
            noise = int(self.noise.get())
            if not all(0 <= i <= 4095 for i in values) or not 0 <= noise <= 512 or x0 == x1 or y0 == y1:
                raise ValueError
        except ValueError:
            messagebox.showerror('XPT2046', tr('Enter distinct axis endpoints from 0–4095 and noise from 0–512.', 'Введите границы 0–4095 с разными концами осей и шум 0–512.'))
            return
        self.sensor_config = (noise,z1,z2,x0,x1,y0,y1)
        self.send('sensor', *self.sensor_config)

    def series(self):
        if not self.frame or self.frame[:2] != (320, 240):
            messagebox.showinfo('XPT2046', tr('Wait for Aurora or MA to start, then open the SSID editor.', 'Дождитесь запуска Aurora или MA и откройте ввод SSID.'))
            return
        self.send('series', [(16 + 32*i, 88) for i in range(8)], 42, 62)

    def draw_board(self):
        c = self.display
        c.delete('all')
        W,H = c.winfo_width(), c.winfo_height()
        if W < 100 or H < 100:
            return
        for x in range(W//2 % 32, W, 32):
            for y in range(H//2 % 32, H, 32):
                c.create_line(x,y,x+1,y,fill='#232323')
        w,h = self.frame[:2] if self.frame else ((240,135) if self.stick else (320,240))
        scale = max(1, min(self.zoom, (W-116)//w, (H-72)//h))
        self.zoom_btn.config(text=f'LCD   {scale}×')
        x,y = (W-w*scale)//2+12,(H-h*scale)//2
        self.rect = x,y,w,h,scale
        l,t,r,b = x-54,y-34,x+w*scale+37,y+h*scale+34
        mid = (t+b)//2
        def box(a,b,d,e,color,edge=''):
            return c.create_rectangle(a,b,d,e,fill=color,outline=edge)
        if self.simulated:
            edge = '#737373'
            box(l,t,r,b,CARD,edge)
            box(l+4,t+4,r-4,b-4,PANEL,LINE)
            c.create_text((l+r)//2,t+15,text=preview.PROFILES[self.board],fill=TEXT,font=(MONO,-13,'bold'))
            c.create_text((l+r)//2,b-15,text=tr('ArkOS    /    UI PREVIEW', 'ArkOS    /    ПРОСМОТР'),fill=MINT,font=(MONO,-12))
            if self.stick:
                for index,dy in enumerate((-32,32),1):
                    c.create_oval(l+7,mid+dy-17,l+41,mid+dy+17,fill=CARD,outline=edge,width=2)
                    c.create_text(l+24,mid+dy,text='AB'[index-1],fill=TEXT,font=(FONT,-14,'bold'))
            box(x-5,y-5,x+w*scale+4,y+h*scale+4,'#000000',LINE)
            self.lcd = c.create_image(x,y,anchor='nw')
            self.show_frame()
            return
        box(l,t,r,b,CARD,'#666666')
        box(l+3,t+3,r-3,b-3,'#141414',LINE)
        for xx in (l+13, r-13):
            for yy in (t+13, b-13):
                for rad, color in [(9,LINE),(8,'#929292'),(6,'#454545'),(5,BG)]:
                    c.create_oval(xx-rad,yy-rad,xx+rad,yy+rad,fill=color,outline='')
        for dy in (-82, 82):
            for dx in (6, 20):
                box(l+dx,mid+dy-11,l+dx+5,mid+dy+11,'#555555',DIM)
            box(l+4,mid+dy-9,l+27,mid+dy+9,LINE,'#888888')
            box(l+8,mid+dy-7,l+23,mid+dy+7,'#bbbbbb')
            c.create_oval(l+10,mid+dy-5,l+20,mid+dy+5,fill=CARD,outline=BG)
            c.create_text(l+16,mid+dy+19,text='EN' if dy<0 else 'BOOT',font=(MONO,-10,'bold'),fill=DIM)
        box(l-9,mid-22,l+25,mid+22,'#bcbcbc','#777777')
        box(l-9,mid-19,l+25,mid-15,TEXT)
        box(l-9,mid+15,l+25,mid+20,'#888888')
        for yy in (mid-10,mid+4):
            box(l+5,yy,l+11,yy+6,LINE)
        box(l+10,t+38,l+21,t+50,DIM,LINE)
        self.led = box(l+12,t+40,l+19,t+48,CARD)
        c.create_text((l+r)//2,t+11,text=self.board.upper(),fill=TEXT,font=(MONO,-11,'bold'))
        c.create_text((l+r)//2,b-11,text='ESP32-WROOM-32   /   2.8″ TFT   /   XPT2046',fill=DIM,font=(MONO,-11))
        box(x-15,y-13,x+w*scale+13,y+h*scale+13,PANEL,LINE)
        box(x-5,y-5,x+w*scale+4,y+h*scale+4,BG,LINE)
        self.lcd = c.create_image(x,y,anchor='nw')
        self.show_frame()

    def show_frame(self):
        if self.frame is None or not self.rect:
            return
        w,h,rgb = self.frame
        if (w,h) != self.rect[2:4]:
            self.draw_board()
            return
        header = f'P6\n{w} {h}\n255\n'.encode()
        # Reuse both Tk buffers, including during the many partial frames at boot.
        if self.native is None or (self.native.width(), self.native.height()) != (w,h):
            self.scaled = None
            self.native = tk.PhotoImage(width=w, height=h)
        self.native.configure(data=header + rgb, format='PPM')
        photo = self.native
        if self.rect[-1] == 2:
            try:
                if self.scaled is None:
                    self.scaled = tk.PhotoImage(width=w*2, height=h*2)
                self.root.tk.call(self.scaled, 'copy', self.native, '-zoom', 2, 2)
                photo = self.scaled
            except (tk.TclError, MemoryError):
                self.scaled = None
                self.zoom = 1
                self.draw_board()
                return
        else:
            self.scaled = None
        self.display.itemconfigure(self.lcd, image=photo)

    def toggle_zoom(self):
        self.zoom = 3 - self.rect[-1]
        if self.zoom == 2 and self.frame:
            w,h = self.frame[:2]
            W,H = 2*w+451,2*h+224
            if W <= self.root.winfo_screenwidth() and H < self.root.winfo_screenheight()-42:
                self.root.geometry(f'{max(W,self.root.winfo_width())}x{max(H,self.root.winfo_height())}')
            elif self.rect[-1] == 1:
                messagebox.showinfo('LCD', tr('2× zoom requires more screen space.', 'Для увеличения до 2× нужно больше места на экране.'))
        self.draw_board()

    def point(self, e):
        x,y,w,h,s = self.rect
        return (e.x-x)//s, (e.y-y)//s

    def hover(self, e):
        if not self.rect or self.stick:
            return False
        x,y = self.point(e)
        inside = 0 <= x < self.rect[2] and 0 <= y < self.rect[3]
        self.display.configure(cursor='crosshair' if inside else '')
        self.cursor.config(text=f'{x:03}, {y:03}' if inside else tr('RMB 28ms', 'ПКМ 28мс'))
        return inside

    def short_click(self, e):
        if self.stick:
            self.physical_button(e,2)
            return
        if self.ready and not self.pressed and self.hover(e):
            self.send('click', *self.point(e))

    def physical_button(self, e, offset):
        if not self.rect: return
        x,y,w,h,s=self.rect
        for i,dy in enumerate((-32,32),1):
            if (e.x-x+30)**2+(e.y-y-h*s//2-dy)**2 <= 18**2:
                self.stick_button(i+offset)

    def pointer(self, phase, e):
        if not self.ready or not self.rect:
            return
        if self.stick:
            if phase=='down': self.physical_button(e,0)
            return
        inside = self.hover(e)
        if phase == 'down' and not inside:
            if self.simulated: return
            dx = e.x - (self.rect[0]-39)
            dy = e.y - self.display.winfo_height()//2
            if abs(dx) <= 15 and abs(abs(dy)-82) <= 14:
                self.reset() if dy < 0 else self.send('boot')
            return
        if phase != 'down' and not self.pressed:
            return
        if phase == 'move' and not inside:
            phase = 'up'
        point = self.point(e)
        if phase == 'move' and point == self.position:
            return
        self.position = point
        self.pressed = phase != 'up'
        # Tk carries the original OS event timestamp even if painting a frame
        # temporarily delayed dispatch of a move or a release.
        stamp = e.time or time.monotonic_ns()//1_000_000
        self.last_pointer = stamp, time.monotonic_ns()//1_000_000
        self.send('pointer', phase, point, stamp, self.timed.get())

    def focus_out(self, e):
        if self.pressed and e.widget == self.root:
            self.pressed = False
            stamp, wall = self.last_pointer
            self.send('pointer', 'up', (0,0), stamp + time.monotonic_ns()//1_000_000 - wall, self.timed.get())

    def log(self, text, clear=False):
        self.terminal.config(state='normal')
        if clear:
            self.terminal.delete('1.0','end')
        self.terminal.insert('end', text.replace('\r',''))
        self.terminal.delete('1.0', 'end-1500lines')
        self.terminal.see('end')
        self.terminal.config(state='disabled')

    def transmit(self):
        self.send('uart', (self.tx.get() + '\r\n').encode())
        self.tx.delete(0, 'end')

    def save(self):
        if self.frame is None:
            return
        path = filedialog.asksaveasfilename(defaultextension='.png', filetypes=[('PNG','*.png')],
                                           initialfile=time.strftime('CYD-%Y%m%d-%H%M%S.png'))
        if path:
            try:
                Path(path).write_bytes(encode_png(*self.frame))
            except OSError as exc:
                messagebox.showerror('PNG', str(exc))

    def open_image(self):
        path = filedialog.askopenfilename(title=tr('ESP32 firmware', 'Прошивка ESP32'), initialdir=self.image.parent,
                                          filetypes=[(tr('ESP32 images', 'Образы ESP32'),'*.bin')])
        if path:
            candidate = Path(path)
            board = device.profile(candidate, self.last_cyd)
            try:
                device.storage(candidate, get_board(board), self.state)
            except Exception as exc:
                messagebox.showerror(tr('Firmware', 'Прошивка'), str(exc))
                return
            self.image = candidate
            if board != self.board:
                self.board = board
                self.configure_sensor()
            self.start()

    def change_board(self, e):
        selected = device.BOARDS[self.combo.get()]
        if self.board == selected:
            return
        if selected not in preview.PROFILES:
            for desktop in ('Aurora','MA','Installer'):
                if self.image == device.bundled(self.last_cyd,desktop) and device.bundled(selected,desktop).is_file():
                    self.image = device.bundled(selected,desktop)
                    break
        self.board = selected
        self.configure_sensor()
        self.start()

    def reset(self):
        if not self.simulated and self.ready and not self.pressed and self.status and not self.status['pending']:
            self.send('reset')
        else:
            self.start()

    def filename(self, event=None):
        width = event.width if event else self.file.master.winfo_width()
        n = max(8, width // 8)
        name = 'UI  /  '+preview.PROFILES[self.board] if self.simulated else self.image.name
        self.file.config(text=name if len(name) <= n else '…' + name[1-n:])

    def start(self):
        self.stop()
        self.combo.current(list(device.BOARDS.values()).index(self.board))
        self.filename()
        self.log(SD_NOTICE+'\n'+tr('Studio does not emulate microSD.\n','Studio не эмулирует microSD.\n'), clear=True)
        self.decoder.reset()
        self.frame = self.status = None
        self.notice_until = 0
        self.draw_board()
        self.boot_btn.config(text=tr('Home', 'Домой') if self.simulated else 'BOOT')
        self.cursor.config(text='A / B' if self.stick else tr('RMB 28ms', 'ПКМ 28мс'))
        if self.simulated:
            self.tab_row.pack_forget()
            for page in self.pages.values(): page.pack_forget()
            self.sim_page.pack(fill='both',expand=True,padx=19)
            self.sim_name.config(text=preview.PROFILES[self.board])
            self.help.config(text=tr('Use A and B on your keyboard or on the board. Shift or right-click to hold.', 'Клавиши A и B или кнопки на плате. Shift или ПКМ — удержание.') if self.stick else
                             tr('Click to tap. Drag down from the top edge for notifications and swipe up to close.', 'Управляйте касаниями мышью. Потяните от верхнего края вниз, чтобы открыть уведомления. Смахните вверх, чтобы закрыть их.'))
            self.sim_state.config(text='')
            self.display.config(cursor='')
            self.pad.pack_forget()
            if self.stick: self.pad.pack(fill='x',before=self.sim_state)
            self.power.config(text=tr('Starting preview…', 'Запуск просмотра…'),fg=GOLD)
            self.conn,endpoint=mp.Pipe()
            self.worker=mp.Process(target=preview.run,args=(endpoint,self.board),daemon=True)
            self.worker.start()
            endpoint.close()
            return
        self.last_cyd = self.board
        if not self.tab_row.winfo_manager():
            self.tab_row.pack(fill='x',before=self.tab_rule,pady=(5,2))
            self.switch('signals')
        for v in self.values.values():
            v.config(text='—')
        from cydemu.machine import qemu_requirement
        if reason := qemu_requirement():
            self.log(reason+'\n'+tr('Choose an EasyWave UI preview.\n','Выберите предпросмотр EasyWave · UI.\n'))
            self.power.config(text=tr('QEMU unavailable; choose UI preview','QEMU недоступна; выберите профиль UI'),fg=GOLD)
            return
        if not self.image.exists():
            self.power.config(text=tr('Choose a .bin image', 'Выберите прошивку .bin'), fg=GOLD)
            return
        self.power.config(text=tr('Starting QEMU…', 'Запуск QEMU…'), fg=GOLD)
        self.conn, endpoint = mp.Pipe()
        self.worker = mp.Process(target=device.run, args=(endpoint,self.image,self.board,self.state,self.wifi), daemon=True)
        self.worker.start()
        endpoint.close()
        self.last_wall = self.wall_start = time.monotonic()
        self.last_virtual = 0
        self.speed = '—'

    def stop(self):
        if self.conn:
            try:
                self.conn.send(('exit',))
            except OSError:
                pass
            self.conn.close()
            self.worker.join(0.6)
            if self.worker.is_alive():
                self.worker.terminate()
                self.worker.join(1)
        self.conn = self.worker = None
        self.ready = self.waiting = self.pressed = False

    def close(self):
        if self.closed:
            return
        self.closed = True
        self.stop()
        self.root.destroy()
        if self.font_loaded:
            ctypes.windll.gdi32.RemoveFontResourceExW(self.font_path, 0x10, None)

    def send(self, *msg):
        if self.ready:
            try:
                self.conn.send(msg)
            except OSError:
                self.ready = False

    def receive(self):
        try:
            if self.conn and self.conn.poll():
                kind, *args = self.conn.recv()
                if kind == 'ready':
                    self.ready = True
                    if not self.simulated:
                        self.send('sensor', *self.sensor_config)
                        self.send('adc', self.voltage.get())
                elif kind=='preview':
                    self.waiting=False
                    ms,flags,frame=args
                    self.status={'virtual_ms':ms,'flags':flags}
                    if frame:
                        self.frame=frame
                        self.show_frame()
                    self.power.config(text=tr('UI preview  ·  no .bin', 'Симуляция UI  ·  без .bin'),fg=GOLD)
                    self.sim_state.config(text='Wi-Fi: %s   BT: %s   MIC: %s' % tuple(tr('ON', 'ВКЛ') if flags & n else tr('OFF', 'ВЫКЛ') for n in (1,2,4)))
                elif kind == 'update':
                    self.waiting = False
                    self.update(*args)
                elif kind == 'error':
                    raise RuntimeError(args[0])
                elif kind == 'notice':
                    self.notice_until = time.monotonic() + 2
                    self.power.config(text=args[0], fg=GOLD)
            if self.ready and not self.waiting:
                self.send('read')
                self.waiting = True
        except (EOFError, OSError, RuntimeError, tk.TclError, MemoryError) as exc:
            self.stop()
            self.native = self.scaled = None
            self.power.config(text=tr('Startup failed  /  see UART', 'Ошибка запуска  /  см. UART'), fg=GOLD)
            self.log('\n' + (str(exc) or tr('QEMU stopped. Check available memory and emulator files.', 'QEMU остановлен. Проверьте свободную память и файлы эмулятора.')))
            self.switch('UART')
        self.root.after(32, self.receive)

    def update(self, status, frame, serial):
        self.status = status
        if serial:
            self.log(self.decoder.decode(serial))
        if frame and (status['display']['initialised'] or status['backlight']['brightness']):
            self.frame = frame
            self.show_frame()
        now = time.monotonic()
        v = status['virtual_ms']
        if now-self.last_wall >= .8:
            self.speed = f'{(v-self.last_virtual)/1000/(now-self.last_wall):.3f}×'
            self.last_wall, self.last_virtual = now, v
        d, t = status['display'], status['touch']
        light = status['backlight']['brightness']
        if not d['initialised']:
            state, color = tr(f'Booting ESP32  ·  {int(now-self.wall_start)} s  ·  see UART', f'Загрузка ESP32  ·  {int(now-self.wall_start)} с  ·  см. UART'), GOLD
        elif not light:
            state, color = tr('Backlight off', 'Подсветка выключена'), GOLD
        elif status['pending'] or t['down']:
            kind = tr('Touch', 'Касание') if t['down'] else tr('Input', 'Ввод')
            state, color = kind + tr('   /   queued: ', '   /   событий в очереди: ') + str(status['pending']), MINT
        else:
            state, color = tr('●  Running   /   Flash 4 MB', '●  Работает   /   Flash 4 МБ'), MINT
        if now >= self.notice_until:
            self.power.config(text=state, fg=color)
        self.display.itemconfigure(self.led, fill=status['led']['hex'])
        baud = status['uart']['baud']
        self.baud.config(text=tr(f'UART0  /  {baud} baud', f'UART0  /  {baud} бод'))
        values = [tr(f'{v/1000:.3f} s', f'{v/1000:.3f} с'), self.speed, status['led']['hex'].upper(), tr(f'{baud} baud', f'{baud} бод'),
                  f"{d['width']} × {d['height']}", f'{light*100:.0f} %', f"{d['pixels_written']:,}".replace(',', ' '),
                  tr(f"{d['bytes']/1024:.1f} KiB", f"{d['bytes']/1024:.1f} КиБ"), f"{t['contacts']}   IRQ {t['irq']}",
                  tr('pressed', 'нажато') if t['down'] else tr(f"{t['hold_ms']} ms", f"{t['hold_ms']} мс"), str(t['samples']),
                  '—' if t['response_ms'] < 0 else tr(f"{t['response_ms']} ms", f"{t['response_ms']} мс")]
        for field, value in zip(self.values.values(), values):
            if field['text'] != value:
                field.config(text=value)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('image', nargs='?', type=Path)
    ap.add_argument('--board', choices=device.BOARDS.values())
    ap.add_argument('--wifi', action='store_true', help=tr('experimental QEMU user network', 'экспериментальная сеть QEMU'))
    ap.add_argument('--state', type=Path, default=device.STATE)
    args = ap.parse_args()
    default = 'wave' if sys.platform!='win32' and not args.image else 'esp32-2432s028r'
    board = args.board or device.profile(args.image or Path(''), default)
    if board in preview.PROFILES and args.image:
        ap.error(tr('Choose a classic CYD profile for .bin files.', 'Для файлов .bin выберите классический профиль CYD.'))
    image = args.image.resolve() if args.image else device.bundled('esp32-2432s028r' if board in preview.PROFILES else board)
    if sys.platform=='win32': ctypes.windll.user32.SetProcessDPIAware()
    root = tk.Tk()
    Studio(root, image, board, args.state.resolve(), args.wifi)
    root.mainloop()


if __name__ == '__main__':
    if device.PORTABLE:
        mp.set_executable(str(device.HERE/'pythonw.exe'))
    mp.freeze_support()
    main()
