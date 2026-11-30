// DriveCar — khung nhận lệnh lái từ web gamepad NQFT, cho cả JOYSTICK và D-PAD.
// Mỗi chỗ có 1 dòng Serial.println; thay dòng đó bằng code chạy động cơ của bạn.
// Mở Serial Monitor ở 115200 baud để xem.
//
// Trên web chọn cách lái ở Cài đặt -> Tay điều khiển:
//
// 1. JOYSTICK — gửi ĐỘ KÉO, từ -100 đến 100 (kéo càng xa số càng lớn, thả tay = 0):
//      d.y > 0 : kéo LÊN     (d.y = 100 là kéo hết cỡ)
//      d.y < 0 : kéo XUỐNG   (d.y = -100 là kéo hết cỡ)
//      d.x > 0 : kéo PHẢI
//      d.x < 0 : kéo TRÁI
//    Kéo chéo thì cả x lẫn y cùng khác 0.
//    Ví dụ dùng độ kéo làm tốc độ: pwm = abs(d.y) * 255 / 100;   (kéo hết cỡ = 255)
//
// 2. D-PAD — 4 NÚT, giống các nút △ ✕ □ ○ (khi lái bằng D-pad thì x = y = 0):
//      d.isPressed(WUD_BIT_UP)     : đang giữ LÊN
//      d.isPressed(WUD_BIT_DOWN)   : đang giữ XUỐNG
//      d.isPressed(WUD_BIT_LEFT)   : đang giữ TRÁI
//      d.isPressed(WUD_BIT_RIGHT)  : đang giữ PHẢI
//    Giữ nhiều nút cùng lúc được. Nút không có độ mạnh nhẹ: tự chọn tốc độ trong code.
//
// Yêu cầu: thư viện WUD_Tournaments 0.7.0 trở lên, board ESP32.

#include <WUD_Tournaments.h>

void setup() {
  Serial.begin(115200);
  Car.setName("AA11"); // tên trên app: RC-Car-AA11
  Car.begin(0);
}

void loop() {
  Car.update();
  const WUD_Data& d = Car.data();

  // Chỉ xử lý khi có gì đó vừa đổi (độ kéo, nút), không cần làm lại mỗi vòng loop().
  if (!d.changed) return;

  // ===== Mất kết nối / mất tín hiệu: luôn DỪNG xe =====
  if (!d.connected || d.failsafe) {
    Serial.println("DUNG (mat tin hieu)");
    return;
  }

  // ===== 1. JOYSTICK: độ kéo -100..100 =====
  if (d.y > 0) {
    Serial.printf("Joystick LEN, keo %d%%\n", d.y);
  }
  if (d.y < 0) {
    Serial.printf("Joystick XUONG, keo %d%%\n", -d.y);
  }
  if (d.x > 0) {
    Serial.printf("Joystick PHAI, keo %d%%\n", d.x);
  }
  if (d.x < 0) {
    Serial.printf("Joystick TRAI, keo %d%%\n", -d.x);
  }

  // ===== 2. D-PAD: 4 nút =====
  if (d.isPressed(WUD_BIT_UP)) {
    Serial.println("D-pad LEN");
  }
  if (d.isPressed(WUD_BIT_DOWN)) {
    Serial.println("D-pad XUONG");
  }
  if (d.isPressed(WUD_BIT_LEFT)) {
    Serial.println("D-pad TRAI");
  }
  if (d.isPressed(WUD_BIT_RIGHT)) {
    Serial.println("D-pad PHAI");
  }

  // ===== Không kéo joystick, không giữ nút D-pad nào: đứng yên =====
  bool joystickIdle = (d.x == 0 && d.y == 0);
  bool dpadIdle = !d.isPressed(WUD_BIT_UP) && !d.isPressed(WUD_BIT_DOWN) &&
                  !d.isPressed(WUD_BIT_LEFT) && !d.isPressed(WUD_BIT_RIGHT);
  if (joystickIdle && dpadIdle) {
    Serial.println("DUNG YEN");
  }
}
