# PANZER_RC

Управление роботом **PANZER** с геймпада **DualSense (PS5)** по Bluetooth Classic.

Плата: **Raspberry Pi Pico W** (earlephilhower arduino-pico, BT Classic через CYW43).
Код PANZER используется только как референс (пины моторов, гудок) — сам проект не меняется.

## Управление

| Орган DualSense | Действие |
|---|---|
| Левый стик | Езда: Y — вперёд/назад, X — поворот |
| Крестовина | Дублирует езду (вверх/вниз/влево/вправо) |
| L2 / R2 | Газ вперёд |
| Треугольник (удерживать) | L2/R2 переключаются на газ **реверса** (назад) |
| Квадрат | Гудок (писалка) |

## Как устроено

- `BluetoothHIDMaster` + `BluetoothHCI` — BT Classic HID host из ядра arduino-pico.
  Подключается к DualSense через inquiry (поиск по Class of Device) и получает
  отчёты HID через `onJoystick` callback.
- `src/main.cpp` — логика робота: читает состояние геймпада, микширует в два
  мотора через `ml()`/`mr()` (те же пины, что в PANZER), гудок на пине BUZ.
- BT Classic включается флагом `PIO_FRAMEWORK_ARDUINO_ENABLE_BLUETOOTH` в
  `platformio.ini` (линкует `liblwip-bt.a` вместо `liblwip.a`).

## Сборка

```bash
cd ~/Documents/PlatformIO/Projects/PANZER_RC
pio run
```

Прошивка: `pio run -t upload` (Pico W в режиме BOOTSEL, либо UF2-буткамп).

## Подключение DualSense

1. Переведите DualSense в режим сопряжения: зажмите **PS** + **Create** 
   (световая полоса начнёт быстро мигать).
2. Прошейте прошивку на Pico W.
3. Прошивка автоматически найдёт и подключится к DualSense при запуске.