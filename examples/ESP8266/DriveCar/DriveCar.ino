// DriveCar (ESP8266 — NodeMCU / Wemos D1 mini) — lái xe (1 module L298N: 2 bên trái/phải)
// bằng web gamepad NQFT, cho cả JOYSTICK và D-PAD, dùng WUD_Tournaments + MKE-M15 (JDY-33) / HC-05.
//
// ESP8266 ít chân GPIO an toàn (không dùng GPIO 6–11 vì nối Flash, tránh GPIO 0 / 2 / A0),
// nên ví dụ này gộp 2 bánh bên trái vào 1 kênh L298N và 2 bánh bên phải vào 1 kênh L298N (6 chân).
//
// ---------------- Đấu dây ----------------
// Module Bluetooth (cắm thẳng RX / TX — RÚT module khỏi RX/TX khi Upload, nạp xong cắm lại + nhấn RST):
//   VCC -> 5V (VIN / VU) hoặc 3.3V    GND -> GND
//   TX (module) -> RX (GPIO3)
//   RX (module) -> TX (GPIO1)
//
// 1 module L298N (rút jumper ENA/ENB để chỉnh tốc độ bằng PWM):
//   Bên trái (FL+BL): IN1 = GPIO5  (D1), IN2 = GPIO4  (D2), ENA = GPIO14 (D5)
//   Bên phải (FR+BR): IN3 = GPIO12 (D6), IN4 = GPIO13 (D7), ENB = GPIO15 (D8)
// Bên nào quay ngược khi xe chạy tiến: đảo HIGH/LOW của bên đó trong code, hoặc đổi 2 dây motor.
//
// Yêu cầu: thư viện WUD_Tournaments 0.9.0 trở lên, board ESP8266 (NodeMCU 1.0 / Generic ESP8266).

#include <WUD_Tournaments.h>

// ======================= KHAI BÁO CHÂN ĐỘNG CƠ =======================
// Dùng số GPIO trực tiếp để biên dịch được trên cả NodeMCU 1.0 lẫn Generic ESP8266 Module.
// Bên trái (FL + BL)
const int LEFT_IN1  = 5;   // D1
const int LEFT_IN2  = 4;   // D2
const int LEFT_EN   = 14;  // D5 (PWM)
// Bên phải (FR + BR)
const int RIGHT_IN1 = 12;  // D6
const int RIGHT_IN2 = 13;  // D7
const int RIGHT_EN  = 15;  // D8 (PWM)

const int PWM_MAX     = 255;
const int TOC_DO_DPAD = 200;  // PWM khi lái bằng D-pad (0..255)

// =====================================================================

void setup() {
  // Đảm bảo dải PWM 0..255 trên mọi phiên bản core ESP8266 (2.x và 3.x).
  analogWriteRange(PWM_MAX);

  pinMode(LEFT_IN1, OUTPUT);   pinMode(LEFT_IN2, OUTPUT);   pinMode(LEFT_EN, OUTPUT);
  pinMode(RIGHT_IN1, OUTPUT);  pinMode(RIGHT_IN2, OUTPUT);  pinMode(RIGHT_EN, OUTPUT);
  analogWrite(LEFT_EN, 0);
  analogWrite(RIGHT_EN, 0);

  Car.setName("8266");            // đúng 4 ký tự -> BLE: RC-Car-8266, SPP: RC-Car-8266-SPP
  Car.beginSerial(Serial, 9600);  // dùng thẳng RX/TX, báo PWM thật lên web
}

void loop() {
  Car.update();
  const CarData& d = Car.data();

  // Chỉ xử lý khi có gì đó vừa đổi (độ kéo, nút), không cần làm lại mỗi vòng loop().
  if (!d.changed) return;

  // ===== Chọn hướng và tốc độ =====
  // huong: 'S' = dừng, 'F' = tiến, 'B' = lùi, 'L' = xoay trái, 'R' = xoay phải
  char huong = 'S';
  int tocDo = 0;  // 0..255

  // 1. JOYSTICK: độ kéo -100..100 -> PWM 0..255
  if (abs(d.y) >= abs(d.x)) {
    if (d.y > 0) { huong = 'F'; tocDo = d.y * PWM_MAX / 100; }
    if (d.y < 0) { huong = 'B'; tocDo = -d.y * PWM_MAX / 100; }
  } else {
    if (d.x > 0) { huong = 'R'; tocDo = d.x * PWM_MAX / 100; }
    if (d.x < 0) { huong = 'L'; tocDo = -d.x * PWM_MAX / 100; }
  }

  // 2. D-PAD: 4 nút, tốc độ cố định
  if (d.isPressed(BTN_UP))    { huong = 'F'; tocDo = TOC_DO_DPAD; }
  if (d.isPressed(BTN_DOWN))  { huong = 'B'; tocDo = TOC_DO_DPAD; }
  if (d.isPressed(BTN_LEFT))  { huong = 'L'; tocDo = TOC_DO_DPAD; }
  if (d.isPressed(BTN_RIGHT)) { huong = 'R'; tocDo = TOC_DO_DPAD; }

  // Mất kết nối / mất tín hiệu: luôn DỪNG xe
  if (!d.connected || d.failsafe) huong = 'S';

  // ===== Chạy động cơ =====
  if (huong == 'F') {
    // TIẾN: cả 2 bên quay tiến
    digitalWrite(LEFT_IN1, HIGH);   digitalWrite(LEFT_IN2, LOW);   analogWrite(LEFT_EN, tocDo);
    digitalWrite(RIGHT_IN1, HIGH);  digitalWrite(RIGHT_IN2, LOW);  analogWrite(RIGHT_EN, tocDo);
    Car.reportPwm(tocDo, tocDo, tocDo, tocDo);
  } else if (huong == 'B') {
    // LÙI: cả 2 bên quay lùi
    digitalWrite(LEFT_IN1, LOW);   digitalWrite(LEFT_IN2, HIGH);   analogWrite(LEFT_EN, tocDo);
    digitalWrite(RIGHT_IN1, LOW);  digitalWrite(RIGHT_IN2, HIGH);  analogWrite(RIGHT_EN, tocDo);
    Car.reportPwm(-tocDo, -tocDo, -tocDo, -tocDo);
  } else if (huong == 'L') {
    // XOAY TRÁI tại chỗ: bên trái lùi, bên phải tiến
    digitalWrite(LEFT_IN1, LOW);    digitalWrite(LEFT_IN2, HIGH);  analogWrite(LEFT_EN, tocDo);
    digitalWrite(RIGHT_IN1, HIGH);  digitalWrite(RIGHT_IN2, LOW);  analogWrite(RIGHT_EN, tocDo);
    Car.reportPwm(-tocDo, tocDo, -tocDo, tocDo);
  } else if (huong == 'R') {
    // XOAY PHẢI tại chỗ: bên trái tiến, bên phải lùi
    digitalWrite(LEFT_IN1, HIGH);   digitalWrite(LEFT_IN2, LOW);   analogWrite(LEFT_EN, tocDo);
    digitalWrite(RIGHT_IN1, LOW);   digitalWrite(RIGHT_IN2, HIGH); analogWrite(RIGHT_EN, tocDo);
    Car.reportPwm(tocDo, -tocDo, tocDo, -tocDo);
  } else {
    // DỪNG: đứng yên
    digitalWrite(LEFT_IN1, LOW);   digitalWrite(LEFT_IN2, LOW);   analogWrite(LEFT_EN, 0);
    digitalWrite(RIGHT_IN1, LOW);  digitalWrite(RIGHT_IN2, LOW);  analogWrite(RIGHT_EN, 0);
    Car.reportPwm(0, 0, 0, 0);
  }
}
