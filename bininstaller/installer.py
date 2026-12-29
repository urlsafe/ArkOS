"""BinInstaller for Windows, macOS and Linux. USB access requires confirmation."""
import subprocess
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
from ark_locale import SD_NOTICE, tr
from downloads import Library
from flash import install, restore, detect
from card import backup_card, restore_card

BG, PANEL, FIELD, TEXT, DIM = '#0a0a0b', '#161618', '#29292d', '#f6f6f8', '#b1b1bc'
MONO = ('Consolas', 10)
EDITIONS = {'Installer': tr('Installer  ·  choose a desktop', 'Installer  ·  выбор оболочки'), 'Aurora': 'Aurora  ·  Old',
            'MA': 'MinimalAurora  ·  Old', 'Minimal': tr('Minimal  ·  example', 'Minimal  ·  учебный пример')}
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
        button(header, tr('Guide ↗', 'Инструкция ↗'), lambda: webbrowser.open(GUIDE), side='right')

        status = row(root, padx=26)
        self.status = label(status, tr('Preparing…', 'Подготовка…'), font=MONO, side='left')
        self.percent = label(status, '', DIM, MONO, side='right')
        track = row(root, FIELD, padx=27, pady=(7, 18))
        track.configure(height=5)
        self.bar = tk.Frame(track, bg=TEXT)

        card = row(root, PANEL, padx=25)
        head = row(card, padx=16, pady=(13, 2))
        label(head, tr('01   /   DEVICE', '01   /   УСТРОЙСТВО'), DIM, MONO, side='left')
        self.detail = label(head, '', font=MONO, side='right')
        first = row(card, padx=11, pady=8)
        self.board = field(first, tr('Board and display controller', 'Плата и контроллер экрана'), 32,
                           [v[0].replace('external SPI',tr('external SPI','внешний SPI')) for v in catalog.BOARDS.values()])
        self.edition = field(first, tr('Firmware', 'Прошивка'), 29)
        self.board.set(tr('Choose a board…', 'Выберите плату…'))
        self.board.bind('<<ComboboxSelected>>', self.choose)
        self.edition.bind('<<ComboboxSelected>>', self.choose)
        second = row(card, padx=11, pady=4)
        self.port = field(second, tr('USB port', 'USB-порт'), 30)
        self.port.bind('<<ComboboxSelected>>', self.choose)
        self.speed = field(second, tr('Baud rate', 'Скорость, бод'), 10, ['460800', '115200'])
        self.speed.current(0)
        self.refresh = button(second, tr('Refresh ports', 'Обновить порты'), self.scan, side='left', anchor='s', padx=6)
        self.detect = button(second, tr('Detect', 'Определить'), self.identify, side='left', anchor='s', padx=6)
        self.suggestion = label(card, '', DIM, fill='x', padx=17)
        self.suggestion.configure(wraplength=700)
        label(card, SD_NOTICE, DIM, fill='x', padx=17).configure(wraplength=675)
        line = row(card, padx=17, pady=(10, 13))
        self.write = button(line, tr('Flash device…', 'Прошить устройство…'), self.confirm, True, side='right')
        self.rollback = button(line, tr('Restore previous data…', 'Откатить старые данные'), self.restore, side='right', padx=6)
        label(line, tr('Flash backup before writing.\nBack up microSD separately.', 'Перед записью создаётся копия flash.\nСкопируйте microSD отдельно.'),
              DIM, side='left')

        tools = row(root, PANEL, padx=25, pady=(12, 0))
        label(tools, tr('02   /   TOOLS', '02   /   ПРОГРАММЫ'), DIM, MONO, fill='x', padx=16, pady=(13, 9))
        line = row(tools, padx=17, pady=(0, 16))
        self.studio_file = catalog.UNIX_STUDIO.get(sys.platform, catalog.STUDIO)
        self.studio = button(line, tr('Download CYD Studio', 'Скачать CYD Studio'), lambda: self.download(self.studio_file), side='left')
        self.sya = button(line, tr('Download SYA!  ·  Windows', 'Скачать SYA!  ·  Windows'), lambda: self.download(catalog.SYA), side='left', padx=9)
        button(line, tr('My files', 'Мои файлы'), lambda: self.open_folder(home), side='right')
        foot = row(root, padx=25, pady=14)
        self.sync = button(foot, tr('Check files', 'Проверить файлы'), self.start, side='right')
        self.sd = button(foot, 'microSD ▾', self.card_menu, side='right', padx=8)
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
        if sys.platform == 'win32':
            os.startfile(folder)
        else:
            subprocess.Popen(['open' if sys.platform=='darwin' else 'xdg-open', str(folder.resolve())])

    def identify(self):
        port = self.ports[self.port.current()].device
        if messagebox.askokcancel('BinInstaller', port+'\n'+tr('Detection will restart the board. Close serial monitors.', 'Определение перезапустит плату. Закройте монитор порта.'), parent=self.root):
            self.run('probe', detect, port)

    def detected(self, result):
        chip, size, options, known = result
        self.update(f'{chip}  ·  {size}', 100)
        self.board.set(tr('Choose a board…', 'Выберите плату…'))
        self.edition.set('')
        self.edition['values'] = ()
        self.detail['text'] = ''
        if known:
            self.board.current(tuple(catalog.BOARDS).index(known))
            self.board.event_generate('<<ComboboxSelected>>')
            self.suggestion['text'] = tr('Previous ArkOS profile. Confirm the display.', 'Профиль установленной ArkOS. Сверьте дисплей.')
        else:
            names = [self.board['values'][tuple(catalog.BOARDS).index(k)] for k in options]
            self.suggestion['text'] = (tr('Check wiring: ', 'Сверьте распиновку: ')+', '.join(names) if names else tr('No matching images.', 'Нет подходящих образов.'))
        self.controls()

    def card_menu(self):
        menu = tk.Menu(self.root, tearoff=False)
        menu.add_command(label=tr('Back up card…','Создать копию карты…'), command=lambda: self.card(False))
        menu.add_command(label=tr('Restore to blank card…','Восстановить на чистую карту…'), command=lambda: self.card(True))
        menu.tk_popup(self.sd.winfo_rootx(), self.sd.winfo_rooty()+self.sd.winfo_height())

    def card(self, restoring):
        if restoring:
            path = filedialog.askopenfilename(parent=self.root, initialdir=self.backups, filetypes=[('microSD','microSD.json')])
            if not path: return
        title = tr('Select card root in a card reader', 'Выберите корень microSD в кардридере')
        root = filedialog.askdirectory(title=title, parent=self.root, mustexist=True)
        if not root: return
        if restoring:
            if messagebox.askyesno('microSD', tr('Restore to ','Восстановить в ')+str(Path(root)/'ArkOS')+'?', default='no', parent=self.root):
                self.run('card', restore_card, Path(path), Path(root))
        else:
            self.run('card', backup_card, Path(root), self.backups)

    def restore(self):
        path = filedialog.askopenfilename(parent=self.root, initialdir=self.backups, filetypes=[('BinInstaller','*.bin')])
        if not path: return
        port = self.ports[self.port.current()].device
        text = f'{port}\n{path}\n\n'+tr('Overwrite all flash, including firmware and settings? Use only your own trusted backup and matching .json. The current flash will be backed up first.', 'Заменить всю flash, включая прошивку и настройки? Используйте только свою проверенную копию с парным .json. Сначала сохраним текущее состояние.')
        text += tr('\nRestore the matching microSD files separately.', '\nФайлы microSD из той же копии восстановите отдельно.')
        if messagebox.askyesno('BinInstaller', text, icon='warning', default='no', parent=self.root):
            self.run('flash', restore, self.library, Path(path), port, int(self.speed.get()), self.backups)

    def scan(self):
        self.suggestion['text'] = ''
        self.ports = sorted(list_ports.comports())
        self.port['values'] = [f'{p.device}  ·  {p.description}' for p in self.ports]
        self.port.set(tr('Select a port…', 'Выберите порт…') if self.ports else tr('No USB ports found', 'USB-порты не найдены'))
        self.controls()

    def choose(self, event):
        if event.widget is self.port: self.suggestion['text'] = ''
        if event.widget is self.board:
            self.profile = tuple(catalog.BOARDS)[self.board.current()]
            _, chip, mb = catalog.BOARDS[self.profile]
            self.detail['text'] = tr(f'{chip}  ·  {mb} MB', f'{chip}  ·  {mb} МБ')
            if self.profile in catalog.EXPERIMENTAL:
                self.detail['text'] += tr(' · Experimental', ' · Экспериментально')
            self.edition['values'] = [EDITIONS[e] for e in catalog.editions(self.profile)]
            self.edition.current(0)
        self.controls()

    def controls(self):
        idle = self.busy is None
        for widget in (self.board, self.port, self.speed, self.edition):
            widget['state'] = 'readonly' if idle else 'disabled'
        for widget in (self.refresh, self.sync, self.sd):
            widget['state'] = 'normal' if idle else 'disabled'
        for widget in (self.detect, self.rollback):
            widget['state'] = 'normal' if idle and self.port.current()>=0 else 'disabled'
        for widget,name in ((self.studio,self.studio_file),(self.sya,catalog.SYA)):
            widget['state'] = 'normal' if idle and self.library.files and name in self.library.files else 'disabled'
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
        text = f'{port}   /   {self.board.get()}\n{catalog.filename(board, edition)}   @ 0x0\n\n' + tr(
            'Check the board and display: USB cannot identify them. Close SYA! and any serial monitor.\n\n'
            'A full flash backup will be saved first. Keep it private. A new layout can erase device keys. '
            'Copy the ArkOS folder on microSD separately.\n\nContinue?',
            'Сверьте модель и дисплей: USB их не определяет. Закройте SYA! и монитор порта.\n\n'
            'Сначала будет сохранена копия всей flash. Храните её в тайне. Новая разметка может стереть ключи устройства. '
            'Скопируйте папку ArkOS с microSD отдельно.\n\nПродолжить?')
        if messagebox.askyesno(tr('Flash ArkOS', 'Запись ArkOS'), text, icon='warning', default='no', parent=self.root):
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
        self.update(tr('Preparing…', 'Подготовка…'), 0)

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
                    self.sync['text'] = tr('Check files', 'Проверить файлы') if self.ready else tr('Retry download', 'Повторить загрузку')
                self.controls()
                if event == 'error':
                    self.update(tr('Operation incomplete', 'Операция не завершена'), 0)
                    messagebox.showerror('BinInstaller', value, parent=self.root)
                elif kind == 'probe':
                    self.detected(value)
                elif kind in ('flash','card'):
                    text, saved = value
                    self.update(text, pct)
                    messagebox.showinfo('BinInstaller', f'{text}\n\n{saved}' if kind=='card' else tr(f'{text}\n\nBackup:\n{saved}', f'{text}\n\nРезервная копия:\n{saved}'), parent=self.root)
                else:
                    self.update(value, pct)
        except Empty:
            self.root.after(60, self.drain)

    def close(self):
        if self.busy:
            messagebox.showinfo('BinInstaller', tr('Wait for the operation to finish.', 'Дождитесь завершения операции.'), parent=self.root)
        else:
            self.root.destroy()


def main():
    root = tk.Tk()
    base = Path(os.environ.get('XDG_DATA_HOME') or Path.home()/'.local/share')
    if sys.platform == 'win32': base = Path(os.environ['LOCALAPPDATA'])
    if sys.platform == 'darwin': base = Path.home()/'Library/Application Support'
    home = base/'ArkOS/BinInstaller'
    if sys.argv[1:] == ['--self-test']:
        root.withdraw()
        from esptool.loader import StubFlasher
        window = Window(root, home)
        for chip in ('esp32', 'esp32s3'):
            if not (Path(StubFlasher.STUB_DIR)/'2'/(chip+'.json')).is_file():
                raise RuntimeError('Missing esptool stub: '+chip)
        if len(set(catalog.IMAGES)) != 2*sum(len(catalog.editions(b)) for b in catalog.BOARDS) or window.write['state'] != 'disabled':
            raise RuntimeError('Invalid startup state')
        root.destroy()
        return
    window = Window(root, home)
    root.after(10, window.start)
    root.mainloop()


if __name__ == '__main__':
    main()
