// ReceiveData (Arduino Uno / Nano) — khung nhận dữ liệu gói CONTROL từ web gamepad NQFT
// dùng thư viện WUD_Tournaments + module Bluetooth MKE-M15 (JDY-33) hoặc HC-05 / HC-06 cắm vào D0 / D1.
//
// Gói CONTROL: web gửi 30 lần/giây, 6 byte [seq, y, x, flags, speedPwm, dpad].
// Car.update() giải mã gói vào Car.data():
//   d.seq       : byte 0, số thứ tự gói 0..255
//   d.y         : byte 1, joystick dọc  -100..100 (dương = LÊN)
//   d.x         : byte 2, joystick ngang -100..100 (dương = PHẢI)
//   d.buttons   : byte 3 (8 nút, bit 0..7) + byte 5 (D-pad, bit 8..11)
//   d.speedPwm  : byte 4, PWM mức tốc độ (chỉ chế độ TEST; thường = 255)
//   d.pressed   : nút vừa nhấn trong lần update() này
//   d.released  : nút vừa thả trong lần update() này
//   d.changed   : true nếu x, y hoặc nút khác gói trước
//
// ---------------- Đấu dây (cắm thẳng D0 / D1) ----------------
//   VCC -> 5V      GND -> GND
//   TX (module) -> D0 (RX Arduino)
//   RX (module) -> D1 (TX Arduino)
//     - MKE-M15 (JDY-33 MakerEdu): cắm thẳng D0/D1 (đã có chuyển mức 3.3V/5V).
//     - HC-05 / HC-06 / JDY-33 trần: chân RX module qua cầu phân áp D1 -- 1kΩ --+-- RX ; +-- 2kΩ -- GND.
//
// LƯU Ý KHI DÙNG D0 / D1:
//   1. Rút module Bluetooth khỏi D0/D1 (hoặc gạt công tắc UART) khi bấm Upload, nạp xong mới cắm lại
//      rồi bấm nút Reset trên Arduino để tự đổi tên MKE-M15.
//   2. Mở Serial Monitor ở đúng 9600 baud để xem dữ liệu nhận được.
//      (setTelemetryEnabled(false) giúp Serial Monitor sạch chữ; khi bấm Connect trên web chờ ~2,4 giây.)
//
// Yêu cầu: thư viện WUD_Tournaments 0.9.0 trở lên, board Arduino Uno / Nano / Mega.

#include <WUD_Tournaments.h>

void setup() {
  Car.setName("UNO1");           // đúng 4 ký tự -> BLE: RC-Car-UNO1, SPP: RC-Car-UNO1-SPP
  Car.beginSerial(Serial, 9600); // dùng thẳng D0/D1, tự gọi setMkeName("UNO1") khi mở
  Car.setTelemetryEnabled(false);// giữ Serial Monitor sạch chữ (không gửi gói nhị phân lên D1)
  Serial.println(F("Dang cho web ket noi (D0/D1, 9600 baud)..."));
}

void loop() {
  Car.update();                  // nhận gói CONTROL mới
  const CarData& d = Car.data();

  // Chỉ in khi joystick hoặc nút thay đổi, để Serial Monitor không bị tràn chữ.
  bool in = d.changed;
  if (in) Serial.println(F("-----"));

  // ----- Joystick -----
  int y = d.y;
  int x = d.x;
  if (in) {
    Serial.print(F("Joystick: x = "));
    Serial.print(x);
    Serial.print(F(", y = "));
    Serial.println(y);
  }

  // Mỗi nút có 3 cách đọc; bỏ dấu // ở dòng muốn dùng:
  //   d.isPressed(nút)   : true SUỐT lúc giữ       (chạy, xoay...)
  //   d.wasPressed(nút)  : true ĐÚNG 1 vòng loop() lúc vừa nhấn (sút, đổi chế độ...)
  //   d.wasReleased(nút) : true ĐÚNG 1 vòng loop() lúc vừa thả

  // ----- 8 nút -----
  if (d.isPressed(BTN_FUNC1))      { if (in) Serial.println(F("Nut FUNC1")); }
  // if (d.wasPressed(BTN_FUNC1))      { Serial.println(F("Vua nhan FUNC1")); }
  // if (d.wasReleased(BTN_FUNC1))     { Serial.println(F("Vua tha FUNC1")); }
  if (d.isPressed(BTN_FUNC2))      { if (in) Serial.println(F("Nut FUNC2")); }
  // if (d.wasPressed(BTN_FUNC2))      { Serial.println(F("Vua nhan FUNC2")); }
  // if (d.wasReleased(BTN_FUNC2))     { Serial.println(F("Vua tha FUNC2")); }
  if (d.isPressed(BTN_SQUARE))     { if (in) Serial.println(F("Nut SQUARE")); }
  // if (d.wasPressed(BTN_SQUARE))     { Serial.println(F("Vua nhan SQUARE")); }
  // if (d.wasReleased(BTN_SQUARE))    { Serial.println(F("Vua tha SQUARE")); }
  if (d.isPressed(BTN_CIRCLE))     { if (in) Serial.println(F("Nut CIRCLE")); }
  // if (d.wasPressed(BTN_CIRCLE))     { Serial.println(F("Vua nhan CIRCLE")); }
  // if (d.wasReleased(BTN_CIRCLE))    { Serial.println(F("Vua tha CIRCLE")); }
  if (d.isPressed(BTN_TRIANGLE))   { if (in) Serial.println(F("Nut TRIANGLE")); }
  // if (d.wasPressed(BTN_TRIANGLE))   { Serial.println(F("Vua nhan TRIANGLE")); }
  // if (d.wasReleased(BTN_TRIANGLE))  { Serial.println(F("Vua tha TRIANGLE")); }
  if (d.isPressed(BTN_CROSS))      { if (in) Serial.println(F("Nut CROSS")); }
  // if (d.wasPressed(BTN_CROSS))      { Serial.println(F("Vua nhan CROSS")); }
  // if (d.wasReleased(BTN_CROSS))     { Serial.println(F("Vua tha CROSS")); }
  if (d.isPressed(BTN_TURN_LEFT))  { if (in) Serial.println(F("Nut TURN_LEFT")); }
  // if (d.wasPressed(BTN_TURN_LEFT))  { Serial.println(F("Vua nhan TURN_LEFT")); }
  // if (d.wasReleased(BTN_TURN_LEFT)) { Serial.println(F("Vua tha TURN_LEFT")); }
  if (d.isPressed(BTN_TURN_RIGHT)) { if (in) Serial.println(F("Nut TURN_RIGHT")); }
  // if (d.wasPressed(BTN_TURN_RIGHT)) { Serial.println(F("Vua nhan TURN_RIGHT")); }
  // if (d.wasReleased(BTN_TURN_RIGHT)){ Serial.println(F("Vua tha TURN_RIGHT")); }

  // ----- D-pad -----
  if (d.isPressed(BTN_UP))    { if (in) Serial.println(F("Nut UP")); }
  // if (d.wasPressed(BTN_UP))    { Serial.println(F("Vua nhan UP")); }
  // if (d.wasReleased(BTN_UP))   { Serial.println(F("Vua tha UP")); }
  if (d.isPressed(BTN_DOWN))  { if (in) Serial.println(F("Nut DOWN")); }
  // if (d.wasPressed(BTN_DOWN))  { Serial.println(F("Vua nhan DOWN")); }
  // if (d.wasReleased(BTN_DOWN)) { Serial.println(F("Vua tha DOWN")); }
  if (d.isPressed(BTN_LEFT))  { if (in) Serial.println(F("Nut LEFT")); }
  // if (d.wasPressed(BTN_LEFT))  { Serial.println(F("Vua nhan LEFT")); }
  // if (d.wasReleased(BTN_LEFT)) { Serial.println(F("Vua tha LEFT")); }
  if (d.isPressed(BTN_RIGHT)) { if (in) Serial.println(F("Nut RIGHT")); }
  // if (d.wasPressed(BTN_RIGHT)) { Serial.println(F("Vua nhan RIGHT")); }
  // if (d.wasReleased(BTN_RIGHT)){ Serial.println(F("Vua tha RIGHT")); }

  // ----- Mức tốc độ -----
  uint8_t speedPwm = d.speedPwm;
  if (in) {
    Serial.print(F("Muc toc do: PWM "));
    Serial.println(speedPwm);
  }
}
