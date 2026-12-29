// ButtonControl (ESP8266 — NodeMCU / Wemos D1 mini) — khung nhận tín hiệu 8 nút từ web gamepad NQFT,
// dùng thư viện WUD_Tournaments + module Bluetooth MKE-M15 (JDY-33) hoặc HC-05 / HC-06.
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
// Module Bluetooth (cắm thẳng RX / TX — RÚT module khỏi RX/TX khi Upload, nạp xong cắm lại + nhấn RST):
//   VCC -> 5V (VIN / VU) hoặc 3.3V    GND -> GND
//   TX (module) -> RX (GPIO3)
//   RX (module) -> TX (GPIO1)
//
// 1 module L298N (2 bên trái/phải; rút jumper ENA/ENB):
//   Bên trái (FL+BL): IN1 = GPIO5  (D1), IN2 = GPIO4  (D2), ENA = GPIO14 (D5)
//   Bên phải (FR+BR): IN3 = GPIO12 (D6), IN4 = GPIO13 (D7), ENB = GPIO15 (D8)
//
// Yêu cầu: thư viện WUD_Tournaments 0.9.0 trở lên, board ESP8266 (NodeMCU 1.0 / Generic ESP8266).

#include <WUD_Tournaments.h>

// ======================= KHAI BÁO CHÂN ĐỘNG CƠ =======================
const int LEFT_IN1  = 5;   // D1
const int LEFT_IN2  = 4;   // D2
const int LEFT_EN   = 14;  // D5 (PWM)

const int RIGHT_IN1 = 12;  // D6
const int RIGHT_IN2 = 13;  // D7
const int RIGHT_EN  = 15;  // D8 (PWM)

const int PWM_MAX     = 255;
int tocDo             = 200;  // tốc độ đang dùng (0..255), đổi bằng FUNC1 / FUNC2
const int BUOC_TOC_DO = 25;   // mỗi lần bấm FUNC1 / FUNC2 tăng / giảm bao nhiêu

bool dangChay = false;        // true khi có bánh đang quay

// =====================================================================

void setup() {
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

  // Nút chạy: thả hết các nút này thì xe dừng.
  const uint16_t NUT_CHAY = BTN_TRIANGLE | BTN_CROSS | BTN_TURN_LEFT | BTN_TURN_RIGHT;
  bool canDung = (d.released & NUT_CHAY) && !(d.buttons & NUT_CHAY);

  // Mất kết nối / mất tín hiệu: luôn DỪNG xe
  if (!d.connected || d.failsafe) canDung = dangChay;

  // ===== DỪNG: đứng yên =====
  if (canDung) {
    digitalWrite(LEFT_IN1, LOW);   digitalWrite(LEFT_IN2, LOW);   analogWrite(LEFT_EN, 0);
    digitalWrite(RIGHT_IN1, LOW);  digitalWrite(RIGHT_IN2, LOW);  analogWrite(RIGHT_EN, 0);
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
    // TIẾN
    digitalWrite(LEFT_IN1, HIGH);   digitalWrite(LEFT_IN2, LOW);   analogWrite(LEFT_EN, tocDo);
    digitalWrite(RIGHT_IN1, HIGH);  digitalWrite(RIGHT_IN2, LOW);  analogWrite(RIGHT_EN, tocDo);
    Car.reportPwm(tocDo, tocDo, tocDo, tocDo);
    dangChay = true;
  }
  if (d.wasPressed(BTN_CROSS)) {
    // LÙI
    digitalWrite(LEFT_IN1, LOW);   digitalWrite(LEFT_IN2, HIGH);   analogWrite(LEFT_EN, tocDo);
    digitalWrite(RIGHT_IN1, LOW);  digitalWrite(RIGHT_IN2, HIGH);  analogWrite(RIGHT_EN, tocDo);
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
    // XOAY TRÁI tại chỗ
    digitalWrite(LEFT_IN1, LOW);    digitalWrite(LEFT_IN2, HIGH);  analogWrite(LEFT_EN, tocDo);
    digitalWrite(RIGHT_IN1, HIGH);  digitalWrite(RIGHT_IN2, LOW);  analogWrite(RIGHT_EN, tocDo);
    Car.reportPwm(-tocDo, tocDo, -tocDo, tocDo);
    dangChay = true;
  }
  if (d.wasPressed(BTN_TURN_RIGHT)) {
    // XOAY PHẢI tại chỗ
    digitalWrite(LEFT_IN1, HIGH);   digitalWrite(LEFT_IN2, LOW);   analogWrite(LEFT_EN, tocDo);
    digitalWrite(RIGHT_IN1, LOW);   digitalWrite(RIGHT_IN2, HIGH); analogWrite(RIGHT_EN, tocDo);
    Car.reportPwm(tocDo, -tocDo, tocDo, -tocDo);
    dangChay = true;
  }
}
