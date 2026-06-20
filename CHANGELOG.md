# Changelog

Все заметные изменения проекта фиксируются в этом файле.

## [2026-05-04] - Переход на ADAU1701 и загрузка DSP-программы

### Добавлено
- Новый драйвер кодека ADAU1701 с базовой интеграцией в Audio HAL.
- Поддержка загрузки DSP-программы по I2C из SPIFFS: путь /spiffs/adau1701.bin.
- Поддержка загрузки DSP-программы из NVS (namespace adau1701, key program).
- Функция сохранения бинарного blob программы в NVS для последующей загрузки на старте.
- Автозагрузка программы в инициализации драйвера: сначала SPIFFS, затем fallback в NVS.

### Изменено
- Компонент boombox_board переведен с new_codec на adau1701.
- Обновлены зависимости компонента для работы с NVS и SPIFFS.
- README приведен к актуальному описанию проекта после удаления audio_equalizer.

### Удалено
- Заглушечный драйвер new_codec.
- Файлы audio_equalizer из main/task.
- Упоминания audio_equalizer в README.

### Исправлено
- Ошибка сборки из-за отсутствующего заголовка audio_equalizer.h в air_task.c.

### Файлы
- [components/boombox_board/boombox_codec_driver/adau1701.c](components/boombox_board/boombox_codec_driver/adau1701.c)
- [components/boombox_board/boombox_codec_driver/adau1701.h](components/boombox_board/boombox_codec_driver/adau1701.h)
- [components/boombox_board/CMakeLists.txt](components/boombox_board/CMakeLists.txt)
- [main/task/air_task.c](main/task/air_task.c)
- [README.md](README.md)

## [2026-02-23] - Стабильность режимов и улучшения WebUI

### Исправлено
- Устранен double-free при быстром переключении AIR, BT и HTTP режимов.
- Добавлены guard-проверки в деинициализации плееров и корректное обнуление указателей.
- Устранен краш LVGL при обращении к удаленным объектам.
- Исправлено переполнение буфера tempebandIDx.

### Добавлено
- Форматирование FM-частоты в WebUI в удобном формате с десятичной частью.
- Поддержка ввода частоты в формате 100.60 и 100,60 в Station Tuning.

### Файлы
- [main/task/bt_task.c](main/task/bt_task.c)
- [main/task/air_task.c](main/task/air_task.c)
- [main/task/http_task.c](main/task/http_task.c)
- [components/gui/gui.c](components/gui/gui.c)
- [components/esp_wifi_manager/frontend/src/components/BoomboxControl.tsx](components/esp_wifi_manager/frontend/src/components/BoomboxControl.tsx)

## [2026-02-16] - Производительность GUI и Watchdog

### Исправлено
- Устранен crash Cache disabled при WiFi и NVS операциях.
- Устранены срабатывания Watchdog на IDLE задачах.

### Изменено
- GUI task закреплена на CPU 1.
- boombox_task получил повышенный приоритет.
- Переведены очереди на неблокирующий режим с защитой от переполнения.
- Обновлена модель тиков LVGL через esp_timer вместо tick hook.

### Результат
- Повышена стабильность при работе WiFi и GUI.
- Снижена нагрузка CPU и улучшена отзывчивость интерфейса.

### Файлы
- [components/gui/gui.c](components/gui/gui.c)
- [main/app_main.c](main/app_main.c)
- [main/boombox.c](main/boombox.c)
