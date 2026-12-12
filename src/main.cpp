#include <Arduino.h>

// ============================================================
// PANZER_RC — управление роботом PANZER с DualSense по Bluetooth
//
// DualSense подключается к ESP32 как HID-устройство (профиль
// Bluetooth Classic, репорт DUALSHOCK/DS5). Читаем HID-репорт
// напрямую через HID_HOST (BluetoothHIDClient / HIDClient).
//
// Управление:
//   левый стик    — ездовое управление (X — поворот, Y — вперёд/назад)
//   крестовина    — дублирует езду
//   L2 / R2       — газ вперёд; если зажат «треугольник» — газ реверса
//   квадрат       — гудок (писалка)
//
// ВАЖНО: здесь ЗАГЛУШКИ управления моторами — в PANZER_BLE_TEST
// их нет (там только джойстик через RemoteXY), поэтому реальные
// пины/протокол моторного контроллера робота надо уточнить.
// ============================================================

#include <HIDClient.h>

// ---------- Пины (заглушки — под real motor driver из PANZER) ----------
// TODO: заменить на реальные пины моторного контроллера робота PANZER.
#define PIN_MOTOR_L_PWM   26   // PWM левого мотора
#define PIN_MOTOR_R_PWM   27   // PWM правого мотора
#define PIN_HORN          14   // пьезо/писалка

// ---------- Оси DualSense в HID-репорте ----------
// Репорт DualSense (0x01, 46+ байт): см. https://github.com/... ds5-hid
// Байты 0x01..0x06: кнопки/оси. Левый стик — байты 1 (X) и 2 (Y), 8 бит.
// Крестовина — байт 2 (биты 4..7). L2/R2 — байты 7/8 (0..255).
#define DS_LEFT_STICK_X   0x01
#define DS_LEFT_STICK_Y   0x02
#define DS_DPAD           0x02   // биты в том же байте
#define DS_L2             0x07
#define DS_R2             0x08
#define DS_TRIANGLE       0x04   // бит кнопки
#define DS_SQUARE         0x08   // бит кнопки

#define STICK_DEADZONE    10     // мёртвая зона стика (0..255)
#define THROTTLE_DEADZONE 2      // мёртвая зона триггеров

int8_t   leftX = 0, leftY = 0;
uint8_t  l2 = 0, r2 = 0;
bool     reverseMode = false;   // зажата ли кнопка «треугольник»
bool     hornOn = false;
int16_t  motorL = 0, motorR = 0;

// ---------- Заглушка: отправка команды моторам ----------
// TODO: заменить на реальный протокол контроллера робота PANZER.
void sendMotors(int16_t left, int16_t right) {
  analogWrite(PIN_MOTOR_L_PWM, map(abs(left), 0, 255, 0, 255));
  analogWrite(PIN_MOTOR_R_PWM, map(abs(right), 0, 255, 0, 255));
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_MOTOR_L_PWM, OUTPUT);
  pinMode(PIN_MOTOR_R_PWM, OUTPUT);
  pinMode(PIN_HORN, OUTPUT);

  // Инициализация Bluetooth + HID-клиент для DualSense
  // TODO: реальный MAC DualSense подставить после сопряжения.
  uint8_t dualsenseMac[6] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  // bt.stop(); bt.init(); bt.setPower(true);
  // HIDClient.addClient(dualsenseMac, hidReportCallback);

  Serial.println("PANZER_RC запущен. Ожидание DualSense...");
}

// Обработка HID-репорта DualSense
void hidReportCallback(uint8_t* report, uint16_t len) {
  if (len < 47) return;

  leftX = report[DS_LEFT_STICK_X];
  leftY = report[DS_LEFT_STICK_Y];
  l2    = report[DS_L2];
  r2    = report[DS_R2];

  uint8_t dpad = report[DS_DPAD];
  uint8_t buttons = report[DS_TRIANGLE];  // упрощённо — под реальный раскладку

  reverseMode = (buttons & (1 << 2)) != 0;   // треугольник

  // --- Езда ---
  int16_t fwd = 0, turn = 0;

  // Левый стик (если вне мёртвой зоны)
  if (abs(leftX - 128) > STICK_DEADZONE) turn = leftX - 128;
  if (abs(leftY - 128) > STICK_DEADZONE) fwd = 128 - leftY;  // вверх = вперёд

  // Крестовина (дублирует)
  if (dpad & 0x10) fwd = 100;        // вверх
  if (dpad & 0x20) fwd = -100;       // вниз
  if (dpad & 0x40) turn = -100;      // влево
  if (dpad & 0x80) turn = 100;       // вправо

  // Триггеры L2/R2 — газ; реверс при зажатом треугольнике
  int16_t throttle = 0;
  if (l2 > THROTTLE_DEADZONE) throttle = max(throttle, (int16_t)l2);
  if (r2 > THROTTLE_DEADZONE) throttle = max(throttle, (int16_t)r2);
  if (reverseMode) throttle = -throttle;

  fwd += throttle;
  fwd = constrain(fwd, -255, 255);

  // Микширование: стик+газ -> левый/правый мотор (аркадное управление)
  motorL = constrain(fwd + turn, -255, 255);
  motorR = constrain(fwd - turn, -255, 255);
  sendMotors(motorL, motorR);

  // --- Квадрат: гудок ---
  hornOn = (buttons & (1 << 3)) != 0;
  tone(PIN_HORN, hornOn ? 2000 : 0);

  delay(10);
}

void loop() {
  // Обработка Bluetooth-стека и HID-клиента
  delay(10);
}