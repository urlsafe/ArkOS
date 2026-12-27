# ArkOS 0.2 — интерфейс стола и модулей

Подключите `#include <ArkOS.h>`. Публичный заголовок — [ArkOS.h](../lib/ArkOS/src/ArkOS.h), экземпляр ядра — `Ark::os`. Внутренние драйверы и исходники Aurora подключать не требуется.

## Контракт рабочего стола

Минимальный `src/desktops/MyDesk/MyDesk.cpp`:

```cpp
#include <ArkOS.h>

class MyDesk final : public Ark::Desktop {
public:
    const char* name() const override { return "MyDesk"; }

    void begin() override {
        auto& tft = Ark::os.display;
        tft.fillScreen(TFT_BLACK);
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.drawString("Hello from MyDesk", 12, 12, 4);
    }

    void onEvent(const Ark::Event& event) override {
        if (event.type == Ark::EventType::Tap)
            Ark::os.display.fillCircle(event.x, event.y, 4, TFT_WHITE);
        if (event.type == Ark::EventType::Home) begin();
    }
};

Ark::Desktop& Ark::desktop() {
    static MyDesk desk;
    return desk;
}
```

В сборке нужна одна реализация `Ark::desktop()`. Она возвращает объект, который ядро использует по ссылке. Инициализируйте устройства и рисуйте в `begin()`, после запуска драйверов. Для периодических действий переопределите `void tick(uint32_t nowMs)`. Проверяйте время через `nowMs - previous >= interval` с беззнаковыми счётчиками. Такой код работает и после переполнения `millis()`.

Ядро вызывает обработчики последовательно в задаче Arduino: сначала у модулей в порядке регистрации, затем у стола. Долгий `delay()` или ожидание в цикле задерживает касания и все последующие обработчики. Доступ к экрану лучше оставить столу.

## Модули

Пример: раз в минуту выводим доступную память. Сохраните в `src/modules/MemoryLog.h`:

```cpp
#pragma once
#include <ArkOS.h>

class MemoryLog final : public Ark::Module {
public:
    void onEvent(const Ark::Event& e) override {
        if (e.type == Ark::EventType::Minute)
            Serial.printf("Heap: %u\n", (unsigned)Ark::os.freeHeap());
    }
};
```

В `src/main.cpp` добавьте `#include "modules/MemoryLog.h"` и `static MemoryLog memoryLog;` на уровне файла. Внутри `setup()` перед `Ark::os.begin(...)` добавьте `Ark::os.attach(memoryLog);`. Для отключения удалите регистрацию. `attach()` возвращает `false` при повторной регистрации, после старта или если уже подключено восемь модулей. Все три обработчика `begin()`, `onEvent()` и `tick()` у модулей необязательны.

## События `Ark::EventType`

| Событие | Значение |
|---|---|
| `Down` | Начало касания, можно подсветить элемент |
| `Tap` | Короткое нажатие завершено, можно выполнить действие |
| `Cancel` | Палец ушёл в сторону или слишком долго удерживался; убрать подсветку |
| `Home` | Нажата физическая кнопка BOOT |
| `Minute` | Сменилась минута |
| `WifiChanged` | Изменилось состояние Wi-Fi, проверьте `wifi.state()` |
| `PingFinished` | Готов результат принятого запроса `wifi.ping()` |
| `BluetoothChanged` | Включение, выключение или изменение состояния клиента SPP |

`event.x` и `event.y` для сенсора имеют диапазоны `0…319` и `0…239`. Начало координат — левый верхний угол. Состояния сервисов опрашиваются в главном цикле; несколько быстрых изменений могут объединиться в одно уведомление. При открытии окна считайте текущее состояние сразу.

## Сервисы

Вызовы с префиксом `os.` предполагают, что в обработчике объявлена ссылка `auto& os = Ark::os;`.

- `os.display` — уже настроенный `TFT_eSPI`. `width()` и `height()` возвращают размеры. Смена поворота дисплея потребует коррекции координат касаний.
- `os.setBrightness(0…255)` и `os.brightness()` — ШИМ подсветки. При нуле сенсор продолжает работать.
- `os.clock.timeStr(buf, sizeof buf)` — `HH:MM` (буфер от 6 байт); `dateStr` — `Sun, 27 Dec` (от 12 байт). В основе `clock.now()` — время сборки плюс прошедшие секунды. `os.uptimeMs()` — 64-битное время работы; `os.freeHeap()` — свободная куча в байтах.

### Wi-Fi и ping

Вызовите `os.wifi.connect(ssid, password)` с данными из интерфейса. Для открытой сети можно опустить пароль. Длина SSID — до 32 байт, пароля — до 64. Третий аргумент — тайм-аут в миллисекундах (по умолчанию 15000). `true` означает принятую попытку. При смене сети сначала вызовите `os.wifi.disconnect()`. Эта функция также выключает радио. Конфигурация станции хранится в RAM.

Вариант обработчика для автоматической проверки своего шлюза:

```cpp
void onEvent(const Ark::Event& e) override {
    auto& wifi = Ark::os.wifi;
    if (e.type == Ark::EventType::WifiChanged && wifi.connected()) {
        Serial.println(wifi.ip());
        if (!wifi.ping(wifi.gateway(), 1000)) Serial.println("Ping not started");
    }
    if (e.type == Ark::EventType::PingFinished) {
        if (wifi.pingState() == Ark::PingState::Reply)
            Serial.printf("Gateway: %u ms\n", (unsigned)wifi.pingMs());
        else Serial.println("No reply");
    }
}
```

`wifi.state()` возвращает `Off`, `Connecting`, `Connected`, `Disconnected`, `Failed` или `TimedOut`. После подключения доступны `ssid()`, `rssi()` (дБм), `ip()` и `gateway()`. `ping(IPAddress, timeoutMs)` отправляет один ICMP Echo на IPv4-адрес. Допускается один активный запрос с тайм-аутом 1…10000 мс. При `false` новый запрос не запущен. `pingState()` возвращает `Idle`, `Pending`, `Reply`, `Timeout`, `Cancelled` или `Error`; `pingMs()` имеет смысл только для `Reply`. При отключении Wi-Fi незавершённый запрос получит `Cancelled` после завершения задачи ICMP. Отсутствие ответа не доказывает потерю связи: роутер может блокировать ICMP.

### Bluetooth Classic SPP

`os.bluetooth.start("MyDesk")` запускает сервер последовательного порта. Имя по умолчанию — `ArkOS`. `enabled()` сообщает о запуске, `connected()` — о наличии клиента. `disconnect()` разрывает сеанс клиента, `stop()` останавливает сервер. Для обмена нужен клиент SPP. BLE и аудиопрофили в API не входят.

```cpp
void tick(uint32_t) override {
    auto& bt = Ark::os.bluetooth;
    if (!bt.connected() || !bt.available()) return;
    int byteRead = bt.read();  // -1, если очередь пуста
    if (byteRead == '?') {
        static const uint8_t reply[] = "ArkOS ready\r\n";
        bt.write(reply, sizeof reply - 1);
    }
}
```

`write()` возвращает число байт, принятых в очередь драйвера. Отправляйте короткие сообщения, чтобы переполненная очередь не задерживала интерфейс. Сервер использует стандартные параметры `BluetoothSerial` Arduino-ESP32. Протокол приложения, проверку клиента и подтверждение опасных действий проектируйте отдельно. Не передавайте пароли и не исполняйте произвольные данные, пришедшие по SPP.
