// ButtonControl (Arduino Uno / Nano) — khung nhận tín hiệu 8 nút từ web gamepad NQFT,
// dùng thư viện WUD_Tournaments + module Bluetooth MKE-M15 (JDY-33) hoặc HC-05 / HC-06.
// Mỗi bánh được điều khiển trực tiếp bằng digitalWrite (chiều quay) và analogWrite (tốc độ).
//
// d.wasPressed(bit)  : true đúng 1 vòng loop() lúc vừa nhấn
// d.isPressed(bit)   : true suốt lúc đang giữ
// d.wasReleased(bit) : true đúng 1 vòng loop() lúc vừa thả
//
// Ví dụ có sẵn:
//   FUNC1 / FUNC2          : giảm / tăng tốc độ (tocDo, 0..255)
//   TRIANGLE / CROSS       : nhấn để chạy tiến / lùi
//   TURN_LEFT / TURN_RIGHT : nhấn để xoay tại chỗ
//   Thả nút chạy           : dừng
//   SQUARE / CIRCLE        : chỗ trống để tự viết thêm (servo, sút banh...)
//
// ---------------- Đấu dây ----------------
// Module Bluetooth (cắm thẳng D0 / D1 — RÚT module khỏi D0/D1 khi Upload, nạp xong cắm lại + Reset):
//   VCC -> 5V      GND -> GND
//   TX (module) -> D0 (RX Arduino)
//   RX (module) -> D1 (TX Arduino; HC-05 trần qua cầu phân áp 1kΩ / 2kΩ)
//
// 2 module L298N (4 chân PWM D5, D6, D9, D10; rút jumper ENA/ENB):
//   FL: IN1=7, IN2=8, EN=5   |   FR: IN1=11, IN2=12, EN=6
//   BL: IN1=A0, IN2=A1, EN=9 |   BR: IN1=A2, IN2=A3, EN=10
//
// Yêu cầu: thư viện WUD_Tournaments 0.9.0 trở lên, board Arduino Uno / Nano / Mega.

#include <WUD_Tournaments.h>

// ======================= KHAI BÁO CHÂN ĐỘNG CƠ =======================
const int FL_IN1 = 7;
const int FL_IN2 = 8;
const int FL_EN  = 5;

const int FR_IN1 = 11;
const int FR_IN2 = 12;
const int FR_EN  = 6;

const int BL_IN1 = A0;
const int BL_IN2 = A1;
const int BL_EN  = 9;

const int BR_IN1 = A2;
const int BR_IN2 = A3;
const int BR_EN  = 10;

const int PWM_MAX     = 255;
int tocDo             = 200;  // tốc độ đang dùng (0..255), đổi bằng FUNC1 / FUNC2
const int BUOC_TOC_DO = 25;   // mỗi lần bấm FUNC1 / FUNC2 tăng / giảm bao nhiêu

bool dangChay = false;        // true khi có bánh đang quay

// =====================================================================

void setup() {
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

  // Nút chạy: thả hết các nút này thì xe dừng.
  const uint16_t NUT_CHAY = BTN_TRIANGLE | BTN_CROSS | BTN_TURN_LEFT | BTN_TURN_RIGHT;
  bool canDung = (d.released & NUT_CHAY) && !(d.buttons & NUT_CHAY);

  // Mất kết nối / mất tín hiệu: luôn DỪNG xe
  if (!d.connected || d.failsafe) canDung = dangChay;

  // ===== DỪNG: 4 bánh đứng yên =====
  if (canDung) {
    digitalWrite(FL_IN1, LOW);  digitalWrite(FL_IN2, LOW);  analogWrite(FL_EN, 0);
    digitalWrite(FR_IN1, LOW);  digitalWrite(FR_IN2, LOW);  analogWrite(FR_EN, 0);
    digitalWrite(BL_IN1, LOW);  digitalWrite(BL_IN2, LOW);  analogWrite(BL_EN, 0);
    digitalWrite(BR_IN1, LOW);  digitalWrite(BR_IN2, LOW);  analogWrite(BR_EN, 0);
    Car.reportPwm(0, 0, 0, 0);
    dangChay = false;
  }
  if (!d.connected || d.failsafe) return;

  // ===== 2 nút giữa: đổi tốc độ =====
  if (d.wasPressed(BTN_FUNC1)) {
    tocDo = constrain(tocDo - BUOC_TOC_DO, 0, PWM_MAX);
  }
  if (d.wasPressed(BTN_FUNC2)) {
    tocDo = constrain(tocDo + BUOC_TOC_DO, 0, PWM_MAX);
  }

  // ===== 4 nút bên phải =====
  if (d.wasPressed(BTN_TRIANGLE)) {
    // TIẾN: 4 bánh quay tiến
    digitalWrite(FL_IN1, HIGH);  digitalWrite(FL_IN2, LOW);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, HIGH);  digitalWrite(FR_IN2, LOW);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, HIGH);  digitalWrite(BL_IN2, LOW);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, HIGH);  digitalWrite(BR_IN2, LOW);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(tocDo, tocDo, tocDo, tocDo);
    dangChay = true;
  }
  if (d.wasPressed(BTN_CROSS)) {
    // LÙI: 4 bánh quay lùi
    digitalWrite(FL_IN1, LOW);  digitalWrite(FL_IN2, HIGH);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, LOW);  digitalWrite(FR_IN2, HIGH);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, LOW);  digitalWrite(BL_IN2, HIGH);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, LOW);  digitalWrite(BR_IN2, HIGH);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(-tocDo, -tocDo, -tocDo, -tocDo);
    dangChay = true;
  }
  if (d.wasPressed(BTN_SQUARE)) {
    // TODO: viết hành động cho nút vuông (ví dụ bật cơ cấu gắp / sút)
  }
  if (d.wasPressed(BTN_CIRCLE)) {
    // TODO: viết hành động cho nút tròn
  }

  // ===== 2 nút quẹo (chỉ hiện trên web khi bánh Omni / Mecanum) =====
  if (d.wasPressed(BTN_TURN_LEFT)) {
    // XOAY TRÁI tại chỗ: bánh trái lùi, bánh phải tiến
    digitalWrite(FL_IN1, LOW);   digitalWrite(FL_IN2, HIGH);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, HIGH);  digitalWrite(FR_IN2, LOW);   analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, LOW);   digitalWrite(BL_IN2, HIGH);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, HIGH);  digitalWrite(BR_IN2, LOW);   analogWrite(BR_EN, tocDo);
    Car.reportPwm(-tocDo, tocDo, -tocDo, tocDo);
    dangChay = true;
  }
  if (d.wasPressed(BTN_TURN_RIGHT)) {
    // XOAY PHẢI tại chỗ: bánh trái tiến, bánh phải lùi
    digitalWrite(FL_IN1, HIGH);  digitalWrite(FL_IN2, LOW);   analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, LOW);   digitalWrite(FR_IN2, HIGH);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, HIGH);  digitalWrite(BL_IN2, LOW);   analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, LOW);   digitalWrite(BR_IN2, HIGH);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(tocDo, -tocDo, tocDo, -tocDo);
    dangChay = true;
  }
}
