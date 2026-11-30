#pragma once
#include <stdint.h>
#include "WUD_Protocol.h"

// Thông số web gửi xuống khi bấm "Lưu vào xe" (ô CONFIG). Thư viện chỉ NHẬN và LƯU vào flash;
// dùng hay không là việc của code bạn (ví dụ nhân trim vào PWM bánh tương ứng).
struct WUD_Config {
  uint8_t trim[4];      // "Bù công suất" FL, FR, BL, BR: 0..100 %
  uint8_t minPwm;       // "PWM tối thiểu" khi bánh đang quay: 0..255
  uint8_t invertMask;   // "Đảo chiều": bit 0..3 = FL, FR, BL, BR
  uint8_t turnSpeed;    // tốc độ xoay khi giữ nút QUẸO: 0..100 %
  bool customMatrix;    // true = người dùng đã sửa "Ma trận hướng" trên web
  int8_t matrix[3][4];  // [Tiến, Ngang, Xoay][FL, FR, BL, BR]: -1, 0 hoặc 1
};

// TOÀN BỘ dữ liệu nhận được từ web, cập nhật mỗi lần gọi Car.update().
// Đọc bằng:  const WUD_Data& d = Car.data();   rồi  d.x, d.y, d.wasPressed(WUD_BIT_CROSS) ...
// Chỉ đọc; thư viện không điều khiển động cơ, bạn tự viết phần chạy xe từ các giá trị này.
class WUD_Data {
public:
  // ===== Kết nối =====
  bool connected = false;     // đang kết nối với web
  bool classic = false;       // true = Bluetooth Classic (Car.beginSerial), false = BLE (Car.begin)
  bool failsafe = true;       // true = không có lệnh mới quá 500 ms -> x = y = 0, mọi nút thả
  uint32_t packets = 0;       // tổng số gói CONTROL đã nhận từ lúc bật nguồn
  uint32_t lastPacketMs = 0;  // millis() lúc nhận gói CONTROL gần nhất (0 = chưa nhận)

  // ===== Gói CONTROL: joystick, nút, D-pad, mức tốc độ (30 lần/giây) =====
  uint8_t seq = 0;            // số thứ tự gói 0..255
  // Joystick: ĐỘ KÉO -100..100, kéo càng xa số càng lớn, thả tay = 0. (Lái bằng D-pad thì x = y = 0.)
  int8_t y = 0;               // trục dọc: dương = kéo LÊN (tiến), âm = kéo XUỐNG (lùi)
  int8_t x = 0;               // trục ngang: dương = kéo PHẢI, âm = kéo TRÁI
  // Nút đang giữ, mỗi bit 1 nút: bit 0..7 = WUD_BIT_FUNC1 ... WUD_BIT_TURN_RIGHT,
  // bit 8..11 = D-pad WUD_BIT_UP, WUD_BIT_DOWN, WUD_BIT_LEFT, WUD_BIT_RIGHT.
  uint16_t buttons = 0;
  uint16_t pressed = 0;       // nút VỪA NHẤN trong lần update() này (0 -> 1)
  uint16_t released = 0;      // nút VỪA THẢ trong lần update() này (1 -> 0; failsafe cũng tính)
  uint8_t speedPwm = 255;     // PWM của mức Chậm / Vừa / Nhanh = 140 / 200 / 255 (chỉ chế độ TEST; thường = 255)
  bool changed = false;       // true nếu lần update() này x, y hoặc nút khác lần trước

  bool isPressed(uint16_t bit) const { return (buttons & bit) != 0; }    // đang giữ
  bool wasPressed(uint16_t bit) const { return (pressed & bit) != 0; }   // vừa nhấn (1 vòng loop)
  bool wasReleased(uint16_t bit) const { return (released & bit) != 0; } // vừa thả (1 vòng loop)

  static constexpr uint8_t BUTTON_COUNT = 12;
  // Tên nút theo số bit 0..11: "FUNC1", "FUNC2", "SQUARE", "CIRCLE", "TRIANGLE", "CROSS",
  // "TURN_LEFT", "TURN_RIGHT", "UP", "DOWN", "LEFT", "RIGHT".
  static const char* buttonName(uint8_t bitIndex) {
    static const char* const NAMES[BUTTON_COUNT] = {"FUNC1",     "FUNC2",      "SQUARE", "CIRCLE",
                                                    "TRIANGLE",  "CROSS",      "TURN_LEFT", "TURN_RIGHT",
                                                    "UP",        "DOWN",       "LEFT",   "RIGHT"};
    return bitIndex < BUTTON_COUNT ? NAMES[bitIndex] : "?";
  }

  // ===== Ô CONFIG: thông số "Lưu vào xe" (lưu flash, còn sau khi tắt nguồn) =====
  WUD_Config config = {{100, 100, 100, 100}, 0, 0, 100, false, {{0}}};
  bool configChanged = false; // true trong đúng lần update() vừa nhận CONFIG mới

  // ===== Gói TEST: nút KIỂM TRA ở trang Động cơ (chạy thử 1 bánh) =====
  bool testActive = false;          // web đang giữ nút KIỂM TRA
  uint8_t testWheel = WUD_TEST_STOP; // 0 = FL, 1 = FR, 2 = BL, 3 = BR; WUD_TEST_STOP = không thử
  int8_t testSpeed = 0;             // tốc độ muốn chạy thử: -100..100 (web dùng 40)
};
