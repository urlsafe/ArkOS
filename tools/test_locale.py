"""Exercise all three Windows UIs without starting USB, network or emulator workers."""
import ctypes
from pathlib import Path
from queue import Queue
import subprocess
import sys
import tkinter as tk
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]


def check(lang):
    # Simulate the user's display language before any module-level labels are created.
    with patch.object(ctypes.windll.kernel32, 'GetUserDefaultUILanguage', return_value={'en':0x409, 'ru':0x419}[lang]):
        import ark_locale
        assert ark_locale.LANGUAGE == lang
    for langid, expected in [(0x819, 'ru'), (0x809, 'en'), (0x407, 'en'), (0, 'en')]:
        with patch.object(ctypes.windll.kernel32, 'GetUserDefaultUILanguage', return_value=langid):
            assert ark_locale.ui_language() == expected

    sys.path.extend(str(ROOT/name) for name in ('bininstaller', 'emulator', 'sya'))
    import installer
    import studio
    import sya

    ru = lang == 'ru'
    root = tk.Tk()
    root.withdraw()
    try:
        with patch('installer.list_ports.comports', return_value=[]):
            app = installer.Window(root, ROOT)
        assert app.write['text'] == ('Прошить устройство…' if ru else 'Flash device…')
        app.board.current(4)
        app.board.event_generate('<<ComboboxSelected>>')
        assert app.profile == 's3-16mb-ili9341'
        assert ('внешний SPI' if ru else 'external SPI') in app.board.get()
        assert ('выбор оболочки' if ru else 'choose a desktop') in app.edition.get()
    finally:
        root.destroy()

    root = tk.Tk()
    root.withdraw()
    try:
        app = sya.Window(root, sya.Connection())
        assert app.port.get() == ('Авто' if ru else 'Auto')
        assert app.status['text'] == ('Поиск по USB…' if ru else 'Searching USB…')
        app.draw({'/modules/wifi':'on | native', '/arkapps/app0':'calculator | 100 B | backup 75 B'})
        assert app.tree.item('/modules/wifi','values')[0] == ('вкл. | встроено' if ru else 'on | native')
        assert ('копия 75 Б' if ru else 'backup 75 B') in app.tree.item('/arkapps/app0','values')[0]
        assert app.items['/modules/wifi'] == 'on | native'
        app.online, app.work = True, Queue()
        app.tree.focus('/modules/wifi')
        with patch('sya.messagebox.askokcancel', return_value=True):
            app.action('off')
        assert app.work.get_nowait() == ('command', 'set wifi off')
        assert 'user$ark-os - set wifi off' in app.console.get('1.0','end')
        assert sya.translated('Checked') == ('Проверка завершена' if ru else 'Checked')
    finally:
        root.destroy()

    root = tk.Tk()
    root.withdraw()
    gui = studio.Studio(root, Path('example.bin'), 'esp32-2432s028r')
    try:
        assert gui.tabs['signals']['text'] == ('Сигналы' if ru else 'Signals')
        assert gui.tabs['sensor']['text'] == ('Сенсор' if ru else 'Touch')
        assert tuple(studio.device.BOARDS.values())[-1] == 's3-16mb'
        assert ('16 МБ' if ru else '16 MB') in gui.combo['values'][-1]
        gui.switch('sensor')
        assert gui.pages['sensor'].winfo_manager() == 'pack'
    finally:
        gui.close()
    print(f'PASS: {lang} / BinInstaller, SYA!, CYD Studio')


if __name__ == '__main__':
    if len(sys.argv) == 1:
        for language in ('en', 'ru'):
            subprocess.run([sys.executable, '-X', 'utf8', __file__, language], check=True)
    else:
        check(sys.argv[1])
