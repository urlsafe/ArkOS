# Рабочий стол на C++

> Рекомендуем использовать microsd минимум на 512 мб для приложений и других хранящихся данных
>
> [Подготовка карты и восстановление](START.md)

Создадим панель Counter, которая показывает время и считает касания или нажатия A. BOOT или удержание A обнуляет счётчик. Пример работает на сенсорных платах и M5Stick, для него нужна отдельная сборка прошивки. Чтобы менять оболочки во время работы, используйте [формат .adesk](INSTALLER.md).

## 1. Проверка окружения

Установите Python 3.12 и выполните из каталога с [platformio.ini](../../platformio.ini):

```sh
python -m pip install platformio==6.2.0
python tools/images.py -j 1 minimal
```

Откройте `dist/ArkOS-Minimal-ili9341.bin` в [CYD Studio](STUDIO.md) с классическим профилем ILI9341. Проверьте изменение яркости касанием и изучите [Minimal.cpp](../../src/desktops/Minimal/Minimal.cpp). Для самой сборки Studio и плата не требуются.

## 2. Каталог рабочего стола

Создайте `src/desktops/Counter/Counter.cpp`. Соблюдайте регистр имён для Linux. Ядро настраивает экран до `begin()`. Для вывода на обоих языках используйте встроенный растровый шрифт:

```cpp
#include <ArkOS.h>

class Counter final : public Ark::Desktop {
    uint32_t count = 0;

    void line(int y, const char* text) {
        Ark::os.display.fillRect(8, y, ARK_SCREEN_W - 16, 22, 0x0000);
        Ark::Text::draw(text, 10, y + 2, 0xffff, 2);
    }

    void drawCount() {
        char text[32];
        snprintf(text, sizeof text, Ark::tr("Count: %lu", "Счёт: %lu"), (unsigned long)count);
        line(50, text);
    }

    void drawClock() {
        char text[6];
        Ark::os.clock.timeStr(text, sizeof text);
        line(90, text);
    }

public:
    const char* name() const override { return "Counter"; }
    void begin() override {
        Ark::os.display.fillScreen(0x0000);
        line(10, Ark::tr("ArkOS / Counter", "ArkOS / Счётчик"));
        drawCount();
        drawClock();
    }
    void onEvent(const Ark::Event& e) override {
        using Ark::EventType;
        switch (e.type) {
            case EventType::Tap:
            case EventType::Select: ++count; drawCount(); break;
            case EventType::Home: count = 0; drawCount(); break;
            case EventType::Minute:
            case EventType::WeatherChanged: drawClock(); break;
            default: break;
        }
    }
};

Ark::Desktop& Ark::desktop() {
    static Counter instance;
    return instance;
}
```

Фабрика возвращает ссылку на объект, который должен существовать и после `setup()`. Для этого подходит локальный статический объект. В сборке нужна одна фабрика. Оставьте `setup()` и `loop()` в [main.cpp](../../src/main.cpp). При изменении числа очищается только одна строка. `WeatherChanged` учитывает изменение смещения UTC между событиями смены минуты.

## 3. Выбор платы

Добавьте в `platformio.ini` два окружения. Наследуются зависимости платы, выводы, разметка и `build_src_filter`, который выбирает `main.cpp`, модули и папку `custom_desktop`.

```ini
[env:counter_cyd]
extends = env:cyd_ili9341
custom_desktop = Counter

[env:counter_plus2]
extends = env:stickc_plus2
custom_desktop = Counter
```

Для другой платы наследуйте [готовое окружение](../../README.ru.md) и задайте новое имя. `ARKOS_STICK` определяет семейство экрана и ввода, `CONFIG_IDF_TARGET_ESP32S3` — чип.

```sh
python tools/images.py -j 1 counter_cyd counter_plus2
```

Файлы CYD: `dist/ArkOS-Counter-ili9341.bin` и `dist/ArkOS-Counter-ili9341-app.bin`. Для Plus2 имена заканчиваются на `stickc-plus2.bin` и `stickc-plus2-app.bin`. Команда `python -m platformio run -e counter_cyd` создаёт приложение в `.pio/build/counter_cyd/firmware.bin`.

## 4. Проверка поведения

1. Откройте полный образ CYD в Studio. Найдите `[ark] ArkOS 0.5.0-dev, desktop: Counter` в UART. На дисплее должны появиться ноль и время. Встроенный предпросмотр Stick запускает MA. Для своей прошивки используйте физическую Plus2.
2. Коснитесь экрана дважды, затем проведите по горизонтали. Значение должно остаться равным двум.
3. Нажмите BOOT или удерживайте A. Счётчик обнулится. Проверьте заголовок и смену минуты.
4. После [проверки платы](HARDWARE.md) выполните `python -m platformio run -e counter_cyd -t upload --upload-port COM5`, затем `python -m platformio device monitor -b 115200 -p COM5`. Подставьте свои окружение и порт.

Экспериментируйте в отдельной копии проекта. Для распространения добавьте проверки символов в `tools/release.py`, обновите матрицу CI и убедитесь в уникальности имён файлов. Изменения в C++ требуют пересборки.

## 5. Общие сенсорные приложения

Унаследуйте [Apps::TouchDesktop](../../lib/ArkApps/src/TouchDesktop.h), чтобы сохранить настройки, каталог, клавиатуру и системные экраны. Скопируйте `src/desktops/MA/MA.cpp` в `src/desktops/MyTheme/MyTheme.cpp`. Переименуйте класс и тип объекта фабрики в `MyTheme`, измените `name()` и подпись в правом верхнем углу. Укажите `custom_desktop = MyTheme` в окружении сенсорной платы.

| Метод | Область ответственности |
|---|---|
| `begin()` | Подключите `Launcher.h`, вызовите `Apps::appearance().load()`, `Desk::launcher.scan()` и `show(Screen::Home)`. |
| `drawDesktop()` | Область 320 × 204 над панелью. Для ярлыков используйте `Desk::launcher.count()` и `Desk::launcher.caption(i)` с нулевого индекса. |
| `drawPanel()` | Нижние 36 строк. `title()` возвращает имя текущего экрана. |
| `refreshClock()` | Время, дата и погода на рабочем столе. |
| `refreshPanelClock()` | Обновление времени на панели, по умолчанию `drawPanel()`. |

Сохраняйте соответствие зон касания рисунку:

- `x = 4…213`, `y = 12…88`: три ячейки по 70 пикселей для ArkStore и первых двух приложений.
- Свайп вниз из `y = 0…27` открывает уведомления, вверх — закрывает и восстанавливает экран.
- `y = 204…239`: `x < 45` — приложения, `x ≥ 278` — настройки, середина — домой. Закрытие приложения — справа вверху.

Передавайте необработанные события и обновления в `Apps::TouchDesktop::onEvent(e)` и `Apps::TouchDesktop::tick(now)`, чтобы работали клавиатура, навигация и микрофон. Для своего управления начните с `Ark::Desktop`. [Реализация кнопок Stick](../../src/desktops/MA/Stick.cpp).

## 6. Добавление модуля

Создайте `src/modules/HeapLog.h`. Этот пример пишет в журнал каждые десять секунд. Беззнаковая разность учитывает переполнение счётчика миллисекунд.

```cpp
#pragma once
#include <ArkOS.h>

class HeapLog final : public Ark::Module {
    uint32_t last = 0;
public:
    void tick(uint32_t now) override {
        if (uint32_t(now - last) < 10000) return;
        last = now;
        Serial.printf("[heap] %u bytes\n", (unsigned)Ark::os.freeHeap());
    }
};
```

В `src/main.cpp` подключите `"modules/HeapLog.h"`, объявите `static HeapLog heapLog;` возле `statusLog` и вызовите `Ark::os.attach(heapLog);` в `setup()` перед `Ark::os.begin(...)`. Проверяйте результат. До запуска доступны восемь разных модулей. [Пример наблюдателя](../../src/modules/StatusLog.h).

## Диагностика

| Симптом | Проверка |
|---|---|
| Не найден `Ark::desktop()` | Регистр каталога, фильтр, условия препроцессора и пространство имён фабрики |
| Несколько определений `desktop()` | Оставьте одну фабрику для выбранного профиля |
| На Stick отсутствует `TFT_eSPI.h` | Используйте `Ark::os.display`, методы M5GFX и условие `ARKOS_STICK` |
| Задержки или пропуск касаний | Уберите ожидание и сетевые вызовы из обработчиков, сократите перерисовку, измерьте записи LCD |
| Ошибка ввода при движении | Запомните клавишу на `Down`, примените на `Tap`, отмените на `Cancel` или свайпе |
| Время отличается на несколько часов | Проверьте Wi-Fi, SNTP и погоду. Обновляйте часы на `WeatherChanged` и `Minute` |

[Справочник API](API.md) · [Тестирование](TESTING.md)
