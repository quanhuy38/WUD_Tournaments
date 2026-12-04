// DriveCar (Arduino Uno / Nano) — lái xe 4 bánh (2 module L298N) bằng web gamepad NQFT,
// cho cả JOYSTICK và D-PAD, dùng thư viện WUD_Tournaments + module MKE-M15 (JDY-33) / HC-05.
// Mỗi bánh được điều khiển trực tiếp bằng digitalWrite (chiều quay) và analogWrite (tốc độ).
//
// ---------------- Đấu dây ----------------
// Module Bluetooth (cắm thẳng D0 / D1 — RÚT module khỏi D0/D1 khi Upload, nạp xong cắm lại + Reset):
//   VCC -> 5V      GND -> GND
//   TX (module) -> D0 (RX Arduino)
//   RX (module) -> D1 (TX Arduino; HC-05 trần qua cầu phân áp 1kΩ / 2kΩ)
//
// 2 module L298N (dùng 4 chân PWM cứng D5, D6, D9, D10; rút jumper ENA/ENB):
//   Bánh   IN1  IN2  PWM(EN)
//   FL     7    8    5
//   FR     11   12   6
//   BL     A0   A1   9
//   BR     A2   A3   10
// Bánh nào quay ngược khi xe chạy tiến: đảo HIGH/LOW của bánh đó trong code, hoặc đổi 2 dây motor.
//
// Yêu cầu: thư viện WUD_Tournaments 0.9.0 trở lên, board Arduino Uno / Nano / Mega.

#include <WUD_Tournaments.h>

// ======================= KHAI BÁO CHÂN ĐỘNG CƠ =======================
// Bánh trước trái (FL)
const int FL_IN1 = 7;
const int FL_IN2 = 8;
const int FL_EN  = 5;
// Bánh trước phải (FR)
const int FR_IN1 = 11;
const int FR_IN2 = 12;
const int FR_EN  = 6;
// Bánh sau trái (BL)
const int BL_IN1 = A0;
const int BL_IN2 = A1;
const int BL_EN  = 9;
// Bánh sau phải (BR)
const int BR_IN1 = A2;
const int BR_IN2 = A3;
const int BR_EN  = 10;

const int PWM_MAX     = 255;  // PWM 8 bit của Arduino Uno (0..255)
const int TOC_DO_DPAD = 200;  // PWM khi lái bằng D-pad (0..255)

// =====================================================================

void setup() {
  // Chân chọn chiều & chân PWM: output, dừng hết lúc khởi động
  pinMode(FL_IN1, OUTPUT);  pinMode(FL_IN2, OUTPUT);  pinMode(FL_EN, OUTPUT);
  pinMode(FR_IN1, OUTPUT);  pinMode(FR_IN2, OUTPUT);  pinMode(FR_EN, OUTPUT);
  pinMode(BL_IN1, OUTPUT);  pinMode(BL_IN2, OUTPUT);  pinMode(BL_EN, OUTPUT);
  pinMode(BR_IN1, OUTPUT);  pinMode(BR_IN2, OUTPUT);  pinMode(BR_EN, OUTPUT);
  analogWrite(FL_EN, 0);
  analogWrite(FR_EN, 0);
  analogWrite(BL_EN, 0);
  analogWrite(BR_EN, 0);

  Car.setName("UNO1");           // đúng 4 ký tự -> BLE: RC-Car-UNO1, SPP: RC-Car-UNO1-SPP
  Car.beginSerial(Serial, 9600); // dùng thẳng D0/D1, báo PWM thật lên web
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
    if (d.y > 0) { huong = 'F'; tocDo = (int)((long)d.y * PWM_MAX / 100); }
    if (d.y < 0) { huong = 'B'; tocDo = (int)((long)(-d.y) * PWM_MAX / 100); }
  } else {
    if (d.x > 0) { huong = 'R'; tocDo = (int)((long)d.x * PWM_MAX / 100); }
    if (d.x < 0) { huong = 'L'; tocDo = (int)((long)(-d.x) * PWM_MAX / 100); }
  }

  // 2. D-PAD: 4 nút, tốc độ cố định
  if (d.isPressed(BTN_UP))    { huong = 'F'; tocDo = TOC_DO_DPAD; }
  if (d.isPressed(BTN_DOWN))  { huong = 'B'; tocDo = TOC_DO_DPAD; }
  if (d.isPressed(BTN_LEFT))  { huong = 'L'; tocDo = TOC_DO_DPAD; }
  if (d.isPressed(BTN_RIGHT)) { huong = 'R'; tocDo = TOC_DO_DPAD; }

  // Mất kết nối / mất tín hiệu: luôn DỪNG xe
  if (!d.connected || d.failsafe) huong = 'S';

  // ===== Chạy từng bánh =====
  if (huong == 'F') {
    // TIẾN: 4 bánh quay tiến
    digitalWrite(FL_IN1, HIGH);  digitalWrite(FL_IN2, LOW);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, HIGH);  digitalWrite(FR_IN2, LOW);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, HIGH);  digitalWrite(BL_IN2, LOW);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, HIGH);  digitalWrite(BR_IN2, LOW);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(tocDo, tocDo, tocDo, tocDo);  // báo lên web: FL, FR, BL, BR (dương = tiến)
  } else if (huong == 'B') {
    // LÙI: 4 bánh quay lùi
    digitalWrite(FL_IN1, LOW);  digitalWrite(FL_IN2, HIGH);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, LOW);  digitalWrite(FR_IN2, HIGH);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, LOW);  digitalWrite(BL_IN2, HIGH);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, LOW);  digitalWrite(BR_IN2, HIGH);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(-tocDo, -tocDo, -tocDo, -tocDo);  // âm = lùi
  } else if (huong == 'L') {
    // XOAY TRÁI tại chỗ: bánh trái lùi, bánh phải tiến
    digitalWrite(FL_IN1, LOW);   digitalWrite(FL_IN2, HIGH);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, HIGH);  digitalWrite(FR_IN2, LOW);   analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, LOW);   digitalWrite(BL_IN2, HIGH);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, HIGH);  digitalWrite(BR_IN2, LOW);   analogWrite(BR_EN, tocDo);
    Car.reportPwm(-tocDo, tocDo, -tocDo, tocDo);
  } else if (huong == 'R') {
    // XOAY PHẢI tại chỗ: bánh trái tiến, bánh phải lùi
    digitalWrite(FL_IN1, HIGH);  digitalWrite(FL_IN2, LOW);   analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, LOW);   digitalWrite(FR_IN2, HIGH);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, HIGH);  digitalWrite(BL_IN2, LOW);   analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, LOW);   digitalWrite(BR_IN2, HIGH);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(tocDo, -tocDo, tocDo, -tocDo);
  } else {
    // DỪNG: 4 bánh đứng yên
    digitalWrite(FL_IN1, LOW);  digitalWrite(FL_IN2, LOW);  analogWrite(FL_EN, 0);
    digitalWrite(FR_IN1, LOW);  digitalWrite(FR_IN2, LOW);  analogWrite(FR_EN, 0);
    digitalWrite(BL_IN1, LOW);  digitalWrite(BL_IN2, LOW);  analogWrite(BL_EN, 0);
    digitalWrite(BR_IN1, LOW);  digitalWrite(BR_IN2, LOW);  analogWrite(BR_EN, 0);
    Car.reportPwm(0, 0, 0, 0);
  }
}
