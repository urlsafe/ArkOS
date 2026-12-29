"""Language of the current user's Windows UI, independent of number/date formats."""
import ctypes
import locale
import sys


def ui_language():
    if sys.platform == 'win32':
        # Primary LANGID covers regional variants of Russian.
        return 'ru' if ctypes.windll.kernel32.GetUserDefaultUILanguage() & 0x3ff == 0x19 else 'en'
    return 'ru' if (locale.getlocale()[0] or '').split('_')[0] == 'ru' else 'en'


LANGUAGE = ui_language()


def tr(english, russian):
    return russian if LANGUAGE == 'ru' else english


SD_NOTICE = tr('We recommend a microSD card of at least 512 MB for apps and other stored data.',
               'Рекомендуем использовать microsd минимум на 512 мб для приложений и других хранящихся данных')
