Подключение железа
Этот проект рассчитан на ESP32-бумбокс с дисплеем, touch-панелью, аудиокодеком, радиомодулем SI4735.

Дисплей
В проекте используется ILI9341 по SPI.

MOSI: GPIO 23
CLK: GPIO 18
CS: GPIO 3
DC: GPIO 2
RESET: GPIO 4
Текущая конфигурация отражена в sdkconfig и в components/drv/lvgl_spi_conf.h.

Touch-панель
Используется XPT2046 по SPI.

MISO: GPIO 19
MOSI: GPIO 23
CLK: GPIO 18
CS: GPIO 5
IRQ: GPIO 27
Дисплей и touch используют общие линии MOSI и CLK.

Аудиовыход
Аудиотракт заведён через board codec и I2S.

BCK: GPIO 33
WS: GPIO 25
DATA OUT: GPIO 32
Кодек и аудиоплата настраиваются в components/boombox_board/boombox_board_v1_0/board_def.h.

Радиомодуль SI4735
SI4735 подключается по I2C и отдельному RESET.

SI4735_SDA(17): ESP32_GPIO 21
SI4735_SCL(18): ESP32_GPIO 22
SI4735_RESET(15): ESP32_GPIO 26

SI4735_BCK(3): ESP32_GPIO 33
SI4735_WS(2): ESP32_GPIO 25
SI4735_DATA OUT(1): ESP32_GPIO 32

Эти значения соответствуют текущей конфигурации проекта.
| Назначение линии | Вариант 1 (Стандарт) | Вариант 2 (Philips) | Вариант 3 (TI / Прочие) |
| :--- | :--- | :--- | :--- |
| **Выбор канала (L/R)** | LRCKL | WS | FS | 25
| **Битовый такт** | BCKL | BCK | DCLK | 33
| **Данные** | Din / Dout | DATA | DATA | 32
