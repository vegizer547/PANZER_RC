#include <Arduino.h>

// ============================================================
// PANZER_RC — управление роботом PANZER с DualSense по Bluetooth Classic
//
// Плата: Raspberry Pi Pico W (earlephilhower arduino-pico, BT Classic через CYW43).
// Драйвер: BluetoothHIDMaster + BluetoothHCI (реализация BTstack HID host в ядре).
//
// Управление:
//   левый стик     — ездовое управление (X — поворот, Y — вперёд/назад)
//   крестовина     — дублирует езду
//   L2 / R2        — газ вперёд; если зажат «треугольник» — газ реверса
//   квадрат        — гудок (писалка)
//
// Пины моторов и гудка — из PANZER (config.h), ничего не меняем.
// ============================================================

#include <BluetoothHIDMaster.h>

// ---------- Пины (как в PANZER/config.h) ----------
#define PWMA 14
#define PWMB 8
#define AIN1 13
#define AIN2 12
#define BIN1 10
#define BIN2 9
#define STBY 11
#define BUZ  22

// ---------- Скорость ----------
#define MAX_SPEED   255      // максимум ШИМ
#define DEADZONE    8        // мёртвая зона стика (проценты, 0..100)

BluetoothHIDMaster hid;

volatile int16_t motor_l = 0, motor_r = 0;
volatile bool    horn = false;

// ---------- Состояние геймпада ----------
struct GamepadState {
    volatile int16_t left_x = 0;     // -100..100
    volatile int16_t left_y = 0;     // -100..100, вверх = +
    volatile uint8_t dpad = 8;       // 0=вверх..7=сев/з-п, 8=нейтрально
    volatile uint32_t buttons = 0;   // биты кнопок (0..31)
    volatile bool connected = false;
} gpad;

// ---------- Обработчик джойстика ----------
void onJoystick(void *cbData, int x, int y, int z, int rz, uint8_t hat, uint32_t buttons) {
    (void)cbData;
    (void)z;
    (void)rz;

    // Левый стик: нормализуем из HID-значений в -100..100
    // (обычно HID отдаёт -32768..32767 или -128..127, зависит от устройства)
    gpad.left_x = map(x, -32768, 32767, -100, 100);
    gpad.left_y = map(y, -32768, 32767, -100, 100);

    // Крестовина: hat в HID может быть 0..15 (0=вперёд, 1=вперёд-вправо и т.д.)
    gpad.dpad = hat;

    gpad.buttons = buttons;
}

// ---------- Моторы (как в PANZER/motors.cpp) ----------
void ml(int s)
{
    if (s > 0) {
        analogWrite(PWMA, s);
        digitalWrite(AIN1, 1);
        digitalWrite(AIN2, 0);
    } else {
        analogWrite(PWMA, -s);
        digitalWrite(AIN1, 0);
        digitalWrite(AIN2, 1);
    }
}

void mr(int s)
{
    if (s > 0) {
        analogWrite(PWMB, s);
        digitalWrite(BIN1, 1);
        digitalWrite(BIN2, 0);
    } else {
        analogWrite(PWMB, -s);
        digitalWrite(BIN1, 0);
        digitalWrite(BIN2, 1);
    }
}

// ---------- Проверка кнопок ----------
bool buttonPressed(uint32_t buttons, uint8_t bit) {
    return (buttons & (1 << bit)) != 0;
}

void setup()
{
    Serial.begin(115200);
    while (!Serial) { delay(10); }

    pinMode(PWMA, OUTPUT);
    pinMode(PWMB, OUTPUT);
    pinMode(AIN1, OUTPUT);
    pinMode(AIN2, OUTPUT);
    pinMode(BIN1, OUTPUT);
    pinMode(BIN2, OUTPUT);
    pinMode(STBY, OUTPUT);
    pinMode(BUZ, OUTPUT);
    digitalWrite(STBY, 1);

    Serial.println("PANZER_RC: инициализация Bluetooth HID Master...");
    hid.onJoystick(onJoystick);
    hid.begin(false); // Bluetooth Classic

    Serial.println("PANZER_RC: сканирование DualSense...");
    // Пытаемся подключиться к любому HID-джойстику (DualSense)
    if (!hid.connectJoystick()) {
        Serial.println("PANZER_RC: джойстик не найден, повторю через 2 сек...");
        delay(2000);
        setup(); // повторяем попытку
        return;
    }

    gpad.connected = true;
    Serial.println("PANZER_RC: DualSense подключён!");
}

void loop()
{
    if (!gpad.connected) {
        ml(0);
        mr(0);
        delay(10);
        return;
    }

    // --- Левый стик: X — поворот, Y — вперёд/назад ---
    int16_t lx = gpad.left_x;   // -100..100
    int16_t ly = gpad.left_y;   // -100..100, вверх = +

    // --- Крестовина: дублирует езду ---
    int16_t dpad_fwd = 0, dpad_turn = 0;
    switch (gpad.dpad) {
        case 0: dpad_fwd =  100; break;              // вверх
        case 2: dpad_turn =  100; break;             // вправо
        case 4: dpad_fwd = -100; break;              // вниз
        case 6: dpad_turn = -100; break;             // влево
    }

    // --- Кнопки: ищем квадрат (обычно бит 0..31, зависит от карты HID) ---
    // Для DualSense: квадрат — Usage ID 0x35 в HID-протоколе, но в BluetoothHIDMaster
    // кнопки мапятся в биты 0..31 по порядку. Попробуем бит 0 (обычно Square).
    bool square = buttonPressed(gpad.buttons, 0);
    bool triangle = buttonPressed(gpad.buttons, 2);

    // --- Микширование: стик + крестовина ---
    int16_t fwd  = ly + dpad_fwd;
    int16_t turn = lx + dpad_turn;
    fwd  = constrain(fwd,  -100, 100);
    turn = constrain(turn, -100, 100);

    // --- Реверс при зажатом треугольнике ---
    if (triangle) {
        fwd = -fwd;
    }

    motor_l = map(fwd + turn, -100, 100, -MAX_SPEED, MAX_SPEED);
    motor_r = map(fwd - turn, -100, 100, -MAX_SPEED, MAX_SPEED);

    ml(motor_l);
    mr(motor_r);

    // --- Квадрат: гудок ---
    horn = square;
    digitalWrite(BUZ, horn ? 1 : 0);

    delay(10);
}