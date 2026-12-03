// ReceiveData — khung nhận dữ liệu gói CONTROL từ web gamepad NQFT.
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
// Yêu cầu: thư viện WUD_Tournaments 0.8.0 trở lên, board ESP32.

#include <WUD_Tournaments.h>

void setup() {
  Serial.begin(115200);
  Car.setName("AA11"); // tên trên app: RC-Car-AA11. Không bắt buộc. Lưu ý phải viết theo cấu trúc chữ - chữ - số - số
  Car.begin(0);
  Serial.println("Dang cho web ket noi...");
}

void loop() {
  Car.update();                    // nhận gói CONTROL mới
  const CarData& d = Car.data();

  // Chỉ in khi joystick hoặc nút thay đổi, để Serial Monitor không bị tràn chữ.
  bool in = d.changed;
  if (in) Serial.println("-----");

  // ----- Joystick -----
  int y = d.y;
  int x = d.x;
  if (in) Serial.printf("Joystick: x = %d, y = %d\n", x, y);

  // Mỗi nút có 3 cách đọc; bỏ dấu // ở dòng muốn dùng:
  //   d.isPressed(nút)   : true SUỐT lúc giữ       (chạy, xoay...)
  //   d.wasPressed(nút)  : true ĐÚNG 1 vòng loop() lúc vừa nhấn (sút, đổi chế độ...)
  //   d.wasReleased(nút) : true ĐÚNG 1 vòng loop() lúc vừa thả

  // ----- 8 nút -----
  if (d.isPressed(BTN_FUNC1))      { if (in) Serial.println("Nut FUNC1"); }
  // if (d.wasPressed(BTN_FUNC1))      { Serial.println("Vua nhan FUNC1"); }
  // if (d.wasReleased(BTN_FUNC1))     { Serial.println("Vua tha FUNC1"); }
  if (d.isPressed(BTN_FUNC2))      { if (in) Serial.println("Nut FUNC2"); }
  // if (d.wasPressed(BTN_FUNC2))      { Serial.println("Vua nhan FUNC2"); }
  // if (d.wasReleased(BTN_FUNC2))     { Serial.println("Vua tha FUNC2"); }
  if (d.isPressed(BTN_SQUARE))     { if (in) Serial.println("Nut SQUARE"); }
  // if (d.wasPressed(BTN_SQUARE))     { Serial.println("Vua nhan SQUARE"); }
  // if (d.wasReleased(BTN_SQUARE))    { Serial.println("Vua tha SQUARE"); }
  if (d.isPressed(BTN_CIRCLE))     { if (in) Serial.println("Nut CIRCLE"); }
  // if (d.wasPressed(BTN_CIRCLE))     { Serial.println("Vua nhan CIRCLE"); }
  // if (d.wasReleased(BTN_CIRCLE))    { Serial.println("Vua tha CIRCLE"); }
  if (d.isPressed(BTN_TRIANGLE))   { if (in) Serial.println("Nut TRIANGLE"); }
  // if (d.wasPressed(BTN_TRIANGLE))   { Serial.println("Vua nhan TRIANGLE"); }
  // if (d.wasReleased(BTN_TRIANGLE))  { Serial.println("Vua tha TRIANGLE"); }
  if (d.isPressed(BTN_CROSS))      { if (in) Serial.println("Nut CROSS"); }
  // if (d.wasPressed(BTN_CROSS))      { Serial.println("Vua nhan CROSS"); }
  // if (d.wasReleased(BTN_CROSS))     { Serial.println("Vua tha CROSS"); }
  if (d.isPressed(BTN_TURN_LEFT))  { if (in) Serial.println("Nut TURN_LEFT"); }
  // if (d.wasPressed(BTN_TURN_LEFT))  { Serial.println("Vua nhan TURN_LEFT"); }
  // if (d.wasReleased(BTN_TURN_LEFT)) { Serial.println("Vua tha TURN_LEFT"); }
  if (d.isPressed(BTN_TURN_RIGHT)) { if (in) Serial.println("Nut TURN_RIGHT"); }
  // if (d.wasPressed(BTN_TURN_RIGHT)) { Serial.println("Vua nhan TURN_RIGHT"); }
  // if (d.wasReleased(BTN_TURN_RIGHT)) { Serial.println("Vua tha TURN_RIGHT"); }

  // ----- D-pad -----
  if (d.isPressed(BTN_UP))    { if (in) Serial.println("Nut UP"); }
  // if (d.wasPressed(BTN_UP))    { Serial.println("Vua nhan UP"); }
  // if (d.wasReleased(BTN_UP))   { Serial.println("Vua tha UP"); }
  if (d.isPressed(BTN_DOWN))  { if (in) Serial.println("Nut DOWN"); }
  // if (d.wasPressed(BTN_DOWN))  { Serial.println("Vua nhan DOWN"); }
  // if (d.wasReleased(BTN_DOWN)) { Serial.println("Vua tha DOWN"); }
  if (d.isPressed(BTN_LEFT))  { if (in) Serial.println("Nut LEFT"); }
  // if (d.wasPressed(BTN_LEFT))  { Serial.println("Vua nhan LEFT"); }
  // if (d.wasReleased(BTN_LEFT)) { Serial.println("Vua tha LEFT"); }
  if (d.isPressed(BTN_RIGHT)) { if (in) Serial.println("Nut RIGHT"); }
  // if (d.wasPressed(BTN_RIGHT)) { Serial.println("Vua nhan RIGHT"); }
  // if (d.wasReleased(BTN_RIGHT)) { Serial.println("Vua tha RIGHT"); }

  // ----- Mức tốc độ -----
  uint8_t speedPwm = d.speedPwm;
  if (in) Serial.printf("Muc toc do: PWM %u\n", speedPwm);
}
