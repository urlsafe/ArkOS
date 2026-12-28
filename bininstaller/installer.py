"""BinInstaller for Windows x64. No device is opened until the user confirms."""
import os
from pathlib import Path
from queue import Empty, Queue
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk
import webbrowser

from serial.tools import list_ports

import catalog
from downloads import Library
from flash import install

BG, PANEL, FIELD, TEXT, DIM = '#0a0a0b', '#161618', '#29292d', '#f6f6f8', '#b1b1bc'
MONO = ('Consolas', 10)
EDITIONS = {'Installer': 'Installer  ·  выбор оболочки', 'Aurora': 'Aurora  ·  встроенная',
            'MA': 'MinimalAurora  ·  встроенная', 'Minimal': 'Minimal  ·  учебный пример'}
GUIDE = 'https://urlsafe.github.io/ArkOS/bininstaller.html'


def row(parent, color=None, **opts):
    frame = tk.Frame(parent, bg=color or parent['bg'])
    frame.pack(fill='x', **opts)
    return frame


def label(parent, text, color=TEXT, font=('Segoe UI', 10), **opts):
    widget = tk.Label(parent, text=text, fg=color, bg=parent['bg'], font=font, anchor='w', justify='left')
    widget.pack(**opts)
    return widget


def button(parent, text, action, primary=False, **opts):
    widget = tk.Button(parent, text=text, command=action, fg=BG if primary else TEXT,
                       bg=TEXT if primary else FIELD, activebackground=DIM, activeforeground=BG,
                       disabledforeground='#777780', relief='flat', bd=0, cursor='hand2',
                       padx=15, pady=7, font=('Segoe UI', 10, 'bold' if primary else 'normal'))
    widget.pack(**opts)
    return widget


def field(parent, title, width, values=()):
    box = tk.Frame(parent, bg=parent['bg'])
    box.pack(side='left', fill='x', expand=True, padx=6)
    label(box, title, DIM, fill='x', pady=(0, 4))
    combo = ttk.Combobox(box, state='readonly', values=values, width=width, font=('Segoe UI', 10))
    combo.pack(fill='x')
    return combo


class Window:
    def __init__(self, root, home):
        self.root = root
        self.backups = home/'backups'
        self.events = Queue()
        self.library = Library(home/catalog.VERSION, lambda text, pct: self.events.put(('progress', text, pct)))
        self.busy = None
        self.ready = False
        root.title('BinInstaller   /   ArkOS')
        root.configure(bg=BG)
        root.option_add('*TCombobox*Listbox.background', FIELD)
        root.option_add('*TCombobox*Listbox.foreground', TEXT)
        root.option_add('*TCombobox*Listbox.font', ('Segoe UI', 10))
        style = ttk.Style(root)
        style.theme_use('clam')
        style.configure('TCombobox', fieldbackground=FIELD, background=FIELD, arrowcolor=TEXT,
                        foreground=TEXT, bordercolor=FIELD, lightcolor=FIELD, darkcolor=FIELD, padding=8)
        style.map('TCombobox', fieldbackground=[('readonly', FIELD)], foreground=[('disabled', DIM), ('readonly', TEXT)],
                  selectbackground=[('readonly', FIELD)], selectforeground=[('readonly', TEXT)])
        header = row(root, padx=25, pady=(15, 12))
        label(header, 'BinInstaller', font=('Segoe UI', 23, 'bold'), side='left')
        label(header, 'ArkOS  /  '+catalog.VERSION, DIM, MONO, side='left', padx=15)
        button(header, 'Инструкция ↗', lambda: webbrowser.open(GUIDE), side='right')

        status = row(root, padx=26)
        self.status = label(status, 'Подготовка…', font=MONO, side='left')
        self.percent = label(status, '', DIM, MONO, side='right')
        track = row(root, FIELD, padx=27, pady=(7, 18))
        track.configure(height=5)
        self.bar = tk.Frame(track, bg=TEXT)

        card = row(root, PANEL, padx=25)
        head = row(card, padx=16, pady=(13, 2))
        label(head, '01   /   УСТРОЙСТВО', DIM, MONO, side='left')
        self.detail = label(head, '', font=MONO, side='right')
        first = row(card, padx=11, pady=8)
        self.board = field(first, 'Плата и контроллер экрана', 32, [v[0] for v in catalog.BOARDS.values()])
        self.edition = field(first, 'Прошивка', 29)
        self.board.set('Выберите плату…')
        self.board.bind('<<ComboboxSelected>>', self.choose)
        self.edition.bind('<<ComboboxSelected>>', self.choose)
        second = row(card, padx=11, pady=4)
        self.port = field(second, 'USB-порт', 30)
        self.port.bind('<<ComboboxSelected>>', self.choose)
        self.speed = field(second, 'Скорость, бод', 10, ['460800', '115200'])
        self.speed.current(0)
        self.refresh = button(second, 'Обновить порты', self.scan, side='left', anchor='s', padx=6)
        line = row(card, padx=17, pady=(15, 17))
        self.write = button(line, 'Прошить устройство…', self.confirm, True, side='right')
        label(line, 'Перед записью создаётся полная копия flash.\nНастройки на плате могут быть удалены.',
              DIM, side='left')

        tools = row(root, PANEL, padx=25, pady=(12, 0))
        label(tools, '02   /   ПРОГРАММЫ ДЛЯ WINDOWS', DIM, MONO, fill='x', padx=16, pady=(13, 9))
        line = row(tools, padx=17, pady=(0, 16))
        self.studio = button(line, 'Скачать CYD Studio  ·  ZIP', lambda: self.download(catalog.STUDIO), side='left')
        self.sya = button(line, 'Скачать SYA!  ·  EXE', lambda: self.download(catalog.SYA), side='left', padx=9)
        button(line, 'Мои файлы', lambda: self.open_folder(home), side='right')
        foot = row(root, padx=25, pady=14)
        self.sync = button(foot, 'Проверить файлы', self.start, side='right')
        label(foot, 'Early alpha · In development', DIM, MONO, side='left')
        root.update_idletasks()
        root.minsize(max(710, root.winfo_reqwidth()), root.winfo_reqheight())
        root.resizable(True, False)
        root.protocol('WM_DELETE_WINDOW', self.close)
        self.scan()
        root.after(60, self.drain)

    @staticmethod
    def open_folder(folder):
        folder.mkdir(parents=True, exist_ok=True)
        os.startfile(folder)

    def scan(self):
        self.ports = sorted(list_ports.comports())
        self.port['values'] = [f'{p.device}  ·  {p.description}' for p in self.ports]
        self.port.set('Выберите порт…' if self.ports else 'USB-порты не найдены')
        self.controls()

    def choose(self, event):
        if event.widget is self.board:
            self.profile = tuple(catalog.BOARDS)[self.board.current()]
            _, chip, mb = catalog.BOARDS[self.profile]
            self.detail['text'] = f'{chip}  ·  {mb} МБ'
            self.edition['values'] = [EDITIONS[e] for e in catalog.editions(self.profile)]
            self.edition.current(0)
        self.controls()

    def controls(self):
        idle = self.busy is None
        for widget in (self.board, self.port, self.speed, self.edition):
            widget['state'] = 'readonly' if idle else 'disabled'
        for widget in (self.refresh, self.sync):
            widget['state'] = 'normal' if idle else 'disabled'
        for widget in (self.studio, self.sya):
            widget['state'] = 'normal' if idle and self.library.files else 'disabled'
        selected = min(self.board.current(), self.edition.current(), self.port.current()) >= 0
        self.write['state'] = 'normal' if idle and selected and self.ready else 'disabled'

    def start(self):
        self.ready = False
        self.run('sync', self.library.sync)

    def confirm(self):
        board = self.profile
        edition = catalog.editions(board)[self.edition.current()]
        port = self.ports[self.port.current()].device
        baud = int(self.speed.get())
        text = (f'{port}   /   {self.board.get()}\n{catalog.filename(board, edition)}   @ 0x0\n\n'
                'Сверьте модель и дисплей: USB их не определяет. Закройте SYA! и монитор порта.\n\n'
                'Будут заменены загрузчик, таблица разделов, прошивка и настройки. '
                'Сначала будет сохранена копия всей flash. Храните её в тайне.\n\nПродолжить?')
        if messagebox.askyesno('Запись ArkOS', text, icon='warning', default='no', parent=self.root):
            self.run('flash', install, self.library, board, edition, port, baud, self.backups)

    def download(self, name):
        target = filedialog.asksaveasfilename(parent=self.root, initialfile=name, defaultextension=Path(name).suffix,
                                              filetypes=[(name, '*'+Path(name).suffix)])
        if target:
            self.run('tool', self.library.tool, name, Path(target))

    def run(self, kind, action, *args):
        if self.busy:
            return
        self.busy = kind
        self.controls()
        self.update('Подготовка…', 0)

        def worker():
            try:
                result = action(*args)
            except (Exception, SystemExit) as exc:
                self.events.put(('error', str(exc) or type(exc).__name__, 0))
            else:
                self.events.put(('done', result, 100))
        threading.Thread(target=worker, daemon=True).start()

    def update(self, text, pct):
        self.status['text'] = text if len(text) < 64 else text[:60]+'…'
        self.bar.place(relwidth=pct/100, relheight=1)
        self.percent['text'] = f'{pct:.0f}%'

    def drain(self):
        try:
            while True:
                event, value, pct = self.events.get_nowait()
                if event == 'progress':
                    self.update(value, pct)
                    continue
                kind, self.busy = self.busy, None
                if kind == 'sync':
                    self.ready = event == 'done'
                    self.sync['text'] = 'Проверить файлы' if self.ready else 'Повторить загрузку'
                self.controls()
                if event == 'error':
                    self.update('Операция не завершена', 0)
                    messagebox.showerror('BinInstaller', value, parent=self.root)
                elif kind == 'flash':
                    text, saved = value
                    self.update(text, pct)
                    messagebox.showinfo('BinInstaller', f'{text}\n\nРезервная копия:\n{saved}', parent=self.root)
                else:
                    self.update(value, pct)
        except Empty:
            self.root.after(60, self.drain)

    def close(self):
        if self.busy:
            messagebox.showinfo('BinInstaller', 'Дождитесь завершения операции.', parent=self.root)
        else:
            self.root.destroy()


def main():
    root = tk.Tk()
    home = Path(os.environ['LOCALAPPDATA'])/'ArkOS/BinInstaller'
    if sys.argv[1:] == ['--self-test']:
        root.withdraw()
        from esptool.loader import StubFlasher
        window = Window(root, home)
        for chip in ('esp32', 'esp32s3'):
            if not (Path(StubFlasher.STUB_DIR)/'2'/(chip+'.json')).is_file():
                raise RuntimeError('Missing esptool stub: '+chip)
        if len(catalog.IMAGES) != 40 or window.write['state'] != 'disabled':
            raise RuntimeError('Invalid startup state')
        root.destroy()
        return
    window = Window(root, home)
    root.after(10, window.start)
    root.mainloop()


if __name__ == '__main__':
    main()
