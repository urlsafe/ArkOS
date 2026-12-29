# ArkOS для ESP32 и ESP32-S3

[English](README.md) · **Русский**

**0.5.0-dev · Early alpha · In development**

ArkOS — модульная прошивка для CYD, ESP32-S3 и M5Stick. Прошейте плату один раз, выберите рабочий стол на Lua и установите приложения из ArkStore. Ядро на Arduino-ESP32 и FreeRTOS отвечает за часы, погоду, звук, Wi-Fi и Bluetooth. В CYD Studio под Windows можно запускать образы для классического ESP32.

[Установка из браузера](https://urlsafe.github.io/ArkOS/install.ru.html) · [Магазин оболочек](https://urlsafe.github.io/ArkOS/shop.ru.html) · [Документация](https://urlsafe.github.io/ArkOS/index.ru.html) · [Предварительный выпуск 0.4.0](https://github.com/urlsafe/ArkOS/releases/tag/0.4.0) · [Сообщить об ошибке](https://github.com/urlsafe/ArkOS/issues)

> Это руководство для версии в разработке. В выпуске 0.4.0 ещё нет ArkStore. Для установки по сети нужны соответствующие каталоги на GitHub Pages. Проверка на физических платах пока не завершена. Перед прошивкой сверьте чип, объём flash, контроллер дисплея и распиновку. Профиль S3 на 16 МБ рассчитан на внешние модули SPI. У платы с названием «CYD S3» могут отличаться шина дисплея и контроллер сенсора.

> Рекомендуем использовать microsd минимум на 512 мб для приложений и других хранящихся данных

[Первые шаги в EasyWave](docs/ru/START.md) · [Отправить отчёт](https://github.com/urlsafe/ArkOS/issues/new/choose)

В профилях с подключением microSD приложения, оболочки, настройки, копии и зашифрованные сети Wi-Fi хранятся на карте. Если она недоступна, данные остаются в ОЗУ до перезагрузки. Штатные M5Stick без настроенного слота используют flash. Сохраните отдельные копии карты и ключей устройства.

Если вы хотите попробовать ArkOS то пожалуйста отправьте отчет о работе в issues! Это помогает нам улучшать апаратность нашей прошивки

## Начало работы с ArkOS-Installer

**Язык.** BinInstaller, CYD Studio и SYA! используют язык системы: русский для русской системы, английский для остальных. На плате откройте **Settings → Appearance → Language** и нажмите **Language: ENG**. Для обратного переключения откройте **Настройки → Оформление → Язык**. ArkOS сохраняет выбор для системы, штатных приложений и оболочек. По умолчанию выбран английский. Обновите ранее установленные пакеты, чтобы получить перевод. Сайт запоминает выбор **ENG / RUS** внизу страницы.

1. В Windows x64 [скачайте BinInstaller.exe](https://urlsafe.github.io/ArkOS/BinInstaller.exe), [сверьте SHA-256](https://urlsafe.github.io/ArkOS/BinInstaller-SHA256.txt) и следуйте [инструкции по USB](docs/ru/BININSTALLER.md). Можно также создать резервную копию и воспользоваться [Web Serial](https://urlsafe.github.io/ArkOS/install.ru.html) в Chrome или Edge на компьютере либо записать полный образ Installer по адресу `0x0`.
2. Вставьте карту FAT32 при выключенном питании. Дождитесь **Check → ArkOS → hi → Setting Aurora**. Выберите **EasyWave** без сети. MinimalAurora (Old) тоже встроена. Aurora (Old) загружается через **Магазин**. На Stick кнопка B перемещает курсор, A подтверждает выбор.
3. При следующих включениях сохранённая оболочка запустится автоматически после короткого показа меню. Для смены откройте **Настройки → Оболочки** или удерживайте A на рабочем столе Stick. Можно [отправить свой файл по USB](https://urlsafe.github.io/ArkOS/shop.ru.html#transfer).

**Восстановление.** Три нажатия BOOT во время **Check** пропустят оставшиеся проверки и отключат автозапуск оболочки на одну загрузку. Два нажатия на логотипе **ArkOS** откроют диагностику **SafeMod** в режиме чтения. На Stick используйте A. [Загрузка, коды ошибок и датчики](docs/ru/INSTALLER.md).

В каждом `.adesk` хранится исходный код Lua. Он рисует интерфейс, обрабатывает ввод, хранит состояние и планирует обновления. Например, в [Ember](desktops/ember.adesk) есть собственный секундомер. ArkOS предоставляет графические функции и системные приложения. Устанавливайте только проверенный код. В [руководстве](docs/ru/INSTALLER.md) есть пример оболочки и описание API.

## Установка калькулятора

1. В EasyWave откройте **Настройки → Настроить Wi-Fi → Подключить Wi-Fi**. Выберите сеть 2,4 ГГц и введите пароль. Для скрытой сети введите имя вручную.
2. Откройте **ArkStore → Калькулятор**. Проверьте автора и начало SHA-256. Подтвердите установку, только если доверяете коду. Вернитесь на главный экран.
3. Нажмите новый ярлык и попробуйте `12 + 34 =`. Закройте приложение крестиком или удерживайте A на Stick. В режиме RAM изменения пропадут при перезапуске.

Раздел **Приложения** позволяет открыть или удалить установленный пакет. Для обновления снова выберите его в ArkStore. [Формат .apa, пример и проверка без сети](docs/ru/APPS.md).

## Рабочие столы

| EasyWave | Настройки | Пароль |
|:---:|:---:|:---:|
| ![EasyWave](docs/screenshots/wave-home-ru.png) | ![EasyWave](docs/screenshots/wave-settings-ru.png) | ![Wi-Fi](docs/screenshots/wave-keyboard.png) |

- **[EasyWave](desktops/easywave.adesk)** — вертикальная навигация, часы с секундами и клавиатура со скрытым паролем.
- **Old · [Aurora](desktops/aurora.adesk)** — заставка, которую можно пропустить, обои, ярлыки, виджет погоды и нижняя панель на сенсорных платах.
- **Old · [MinimalAurora](desktops/minimalaurora.adesk)** сразу открывает рабочий стол без анимации и обоев. Доступны все приложения. У обеих оболочек есть управление двумя кнопками на Stick.
- **[Terminal](desktops/terminal.adesk)** показывает команды и текущую диагностику. В **[Ember](desktops/ember.adesk)** есть секундомер и быстрый доступ к настройкам звука.
- Снимки выше сделаны в профиле EasyWave в CYD Studio.
- **[Minimal](src/desktops/Minimal/Minimal.cpp)** — учебный пример в одном файле. Касание меняет яркость, BOOT восстанавливает максимальную яркость, а ENG / RUS переключает язык.

## Программы для компьютера

**[BinInstaller](docs/ru/BININSTALLER.md)** автоматически скачивает и проверяет все образы. Выберите плату, дисплей, прошивку и USB-порт для резервного копирования и прошивки. Здесь же можно скачать CYD Studio и SYA! без подключения платы. Для Linux x64 и macOS ARM64 предусмотрены BinInstaller и режимы предпросмотра Studio.

**[SYA! · SetYourArk!](docs/ru/SYA.md)** — экспериментальный диспетчер устройств по USB. Он показывает структуру системы, устанавливает локальные пакеты, меняет назначение функций и управляет ArkOS без рабочего стола. В руководстве описаны RunRun, ZsaSH и ограничения отката. [Скачать установщик для Windows x64](https://urlsafe.github.io/ArkOS/SYA-Setup-win64.exe).

Распакуйте весь `CYD-Studio-win64.zip` и запустите `CYD-Studio.exe`. Выберите **CYD 320x240 / EasyWave · UI** или **M5StickC Plus2 / EasyWave · UI**, чтобы попробовать новый интерфейс без QEMU. Для исполнения прошивки нажмите **Открыть .bin** и выберите `firmware/ArkOS-Installer-ili9341.bin`. В профилях **MA · UI** доступна имитация ArkStore с локальной копией калькулятора.

Четыре профиля классического ESP32 выполняют `.bin` в QEMU. Три профиля **MA · UI** запускают код рабочего стола на C++ с имитацией драйверов StickC Plus2, StickS3 и ESP32-S3. [Управление и ограничения Studio](docs/ru/STUDIO.md).

## Выбор прошивки

В разделе **Мои файлы** BinInstaller хранит 27 полных образов и 27 файлов приложения. Все 14 профилей Installer поддерживают оболочки `.adesk` и приложения `.apa`. В отдельных Aurora и MA рабочий стол встроен, приложения можно устанавливать. В Minimal нет среды выполнения пакетов. [Подключение, калибровка и прошивка](docs/ru/HARDWARE.md).

В [экспериментальном каталоге](docs/boards.csv) также перечислены 187 определений PlatformIO для своих сборок с внешними ST7789, A/B и microSD. Это **не 187 подтверждённых совместимых устройств**. [Генератор и ограничения подключения](docs/ru/HARDWARE.md).

| Плата и дисплей | Окружение PlatformIO | Полный образ для адреса 0x0 |
|---|---|---|
| CYD ILI9341 | `arkos` | `ArkOS-Installer-ili9341.bin` |
| CYD ST7789 | `arkos_st7789` | `ArkOS-Installer-st7789.bin` |
| E32R28T ILI9341 | `arkos_e32r28t_ili9341` | `ArkOS-Installer-e32r28t-ili9341.bin` |
| E32R28T ST7789 | `arkos_e32r28t_st7789` | `ArkOS-Installer-e32r28t-st7789.bin` |
| S3 16 МБ, SPI ILI9341 | `arkos_s3_16mb` | `ArkOS-Installer-s3-16mb-ili9341.bin` |
| M5StickC Plus2 | `arkos_stickc_plus2` | `ArkOS-Installer-stickc-plus2.bin` |
| M5StickC Plus2 + внешняя microSD · экспериментально | `arkos_stickc_plus2_sd` | `ArkOS-Installer-stickc-plus2-sd.bin` |
| M5StickS3 | `arkos_sticks3` | `ArkOS-Installer-sticks3.bin` |
| M5Stack Cardputer · экспериментально | `arkos_cardputer` | `ArkOS-Installer-cardputer.bin` |
| M5StickC Plus · экспериментально | `arkos_stickc_plus` | `ArkOS-Installer-stickc-plus.bin` |
| LilyGO T-Embed · экспериментально | `arkos_t_embed` | `ArkOS-Installer-t-embed.bin` |
| Waveshare ESP32-S3-LCD-1.47 · экспериментально | `arkos_waveshare_s3_lcd_147` | `ArkOS-Installer-waveshare-s3-lcd-147.bin` |
| ESP32 ST7789 A/B · экспериментально | `arkos_buttons_esp32` | `ArkOS-Installer-buttons-esp32.bin` |
| ESP32-S3 ST7789 A/B · экспериментально | `arkos_buttons_s3` | `ArkOS-Installer-buttons-s3.bin` |
| CYD ILI9341 | `cyd_ili9341` | `ArkOS-Aurora-ili9341.bin` |
| CYD ST7789 | `cyd_st7789` | `ArkOS-Aurora-st7789.bin` |
| E32R28T ILI9341 | `e32r28t_ili9341` | `ArkOS-Aurora-e32r28t-ili9341.bin` |
| E32R28T ST7789 | `e32r28t_st7789` | `ArkOS-Aurora-e32r28t-st7789.bin` |
| CYD ILI9341 | `ma` | `ArkOS-MA-ili9341.bin` |
| CYD ST7789 | `ma_st7789` | `ArkOS-MA-st7789.bin` |
| E32R28T ILI9341 | `ma_e32r28t_ili9341` | `ArkOS-MA-e32r28t-ili9341.bin` |
| E32R28T ST7789 | `ma_e32r28t_st7789` | `ArkOS-MA-e32r28t-st7789.bin` |
| CYD ILI9341 | `minimal` | `ArkOS-Minimal-ili9341.bin` |
| S3 16 МБ, SPI ILI9341 | `s3_16mb` | `ArkOS-Aurora-s3-16mb-ili9341.bin` |
| S3 16 МБ, SPI ILI9341 | `ma_s3_16mb` | `ArkOS-MA-s3-16mb-ili9341.bin` |
| M5StickC Plus2 | `stickc_plus2` | `ArkOS-MA-stickc-plus2.bin` |
| M5StickS3 | `sticks3` | `ArkOS-MA-sticks3.bin` |

Полный образ перезаписывает загрузчик, таблицу разделов и настройки в области записи. Для пакетов нужен раздел `desks`. При переходе со старой отдельной сборки создайте резервную копию и запишите полный образ. Файл `*-app.bin` можно записывать по адресу `0x10000` только при совместимом загрузчике, разметке и выбранном первом слоте приложения.

## Сборка из исходников

Используйте Python 3.12 в виртуальном окружении. Выполните команды из папки с [platformio.ini](platformio.ini). При первом запуске PlatformIO скачает компиляторы и библиотеки.

```sh
python -m pip install platformio==6.2.0
python tools/images.py -j 1 arkos
python tools/release.py arkos
```

Подставьте нужное окружение из таблицы. Команда `python tools/images.py --all -j 1` последовательно собирает все варианты. `python -m platformio run -e ma` создаёт только файлы PlatformIO в `.pio/build/ma/`. Для своей оболочки начните с [примера на Lua](docs/ru/INSTALLER.md).

## Управление

- В **Настройках** собраны Wi-Fi, Bluetooth, динамик, микрофон, время и погода, оформление и сведения об ArkOS. **Оформление** сохраняет тему, язык, яркость и виджеты. В Installer пункт **Оболочки** открывает выбор рабочего стола.
- **Уведомления:** проведите вниз от верхнего края, чтобы увидеть время, состояние связи и погоду. Смахните вверх или нажмите **×**, чтобы вернуться к текущему экрану, включая ввод пароля и запущенное приложение.
- **Stick:** B — дальше, удержание B — предыдущий пункт, A — выбор, удержание A — назад. Для панели уведомлений выберите **Уведомления**. Свои оболочки могут назначать кнопки иначе.

| Приложения | Клавиатура Wi-Fi | Уведомления |
|:---:|:---:|:---:|
| ![Приложения и ArkStore](docs/screenshots/menu.png) | ![Ввод SSID](docs/screenshots/keyboard.png) | ![Уведомления](docs/screenshots/notifications.png) |

Wi-Fi работает на частоте 2,4 ГГц. Выберите сеть и введите пароль. Для открытой сети оставьте поле пустым. Имя скрытой сети вводится вручную. ArkOS сохраняет до четырёх сетей с AES-256-GCM и при запуске подключается к последней. В режиме RAM пароль не сохраняется. После подключения плата запрашивает сетевое время, определяет примерное местоположение через GeoJS и получает погоду и смещение UTC от Open-Meteo. [Конфиденциальность и фиксированные координаты](docs/ru/API.md). Bluetooth включается по запросу.

## Руководства для разработчиков

- [Устройство проекта](docs/ru/ARCHITECTURE.md) — загрузка, события, отрисовка и фоновые задачи.
- [Оболочка .adesk](docs/ru/INSTALLER.md) — Lua, передача по USB, восстановление и публикация.
- [Приложение .apa](docs/ru/APPS.md) — ArkStore, жизненный цикл и тестирование.
- [Рабочий стол на C++](docs/ru/DESKTOP.md) — пример, общие приложения, кнопки и модули.
- [Справочник API](docs/ru/API.md) — события, состояния и ограничения служб.
- [Платы и прошивка](docs/ru/HARDWARE.md) — распиновка, различия плат и первый запуск.
- [CYD Studio](docs/ru/STUDIO.md) — режимы, управление и сборка.
- [Тестирование и выпуск](docs/ru/TESTING.md) — проверки и измерения.

## Лицензии

Собранный [BinInstaller](docs/ru/BININSTALLER.md) включает esptool и распространяется по [GPL-2.0-or-later](emulator/LICENSE). Авторский исходный код ArkOS остаётся доступен по MIT.

Installer, Aurora и MA включают [Lua 5.4.8](lib/ArkLua/README.md), © 1994–2025 Lua.org, PUC-Rio, [лицензия MIT](lib/ArkLua/src/lua.h).

Прошивка ArkOS и документация — [MIT](LICENSE). Poppins — [SIL OFL](tools/fonts/Poppins-OFL.txt). CYD Studio — [GPL-2.0-or-later](emulator/LICENSE), частично основана на [Wontfallo/CYD-Emulator](https://github.com/Wontfallo/CYD-Emulator). [QEMU и другие компоненты](docs/ru/STUDIO.md). Данные о погоде предоставляет [Open-Meteo](https://open-meteo.com/), местоположение определяет [GeoJS](https://www.geojs.io/).
