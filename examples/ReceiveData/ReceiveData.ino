// ReceiveData — xem web gamepad NQFT đang gửi gì xuống xe.
// Mở Serial Monitor ở 115200 baud, kết nối web với xe, rồi thử kéo joystick / bấm nút.
// Mỗi khi có gì đó thay đổi, Serial Monitor in ra 1 bảng như sau:
//
//   ----------- Du lieu nhan duoc -----------
//   Ket noi     : CO
//   Joystick    : x = 0, y = 85  -> keo LEN 85%
//   D-pad       : (khong giu nut nao)
//   Nut dang giu: CROSS
//   Vua nhan    : CROSS
//   Vua tha     : (khong)
//
// Toàn bộ dữ liệu nằm trong Car.data():
//   d.connected       : true = đang kết nối với web
//   d.x, d.y          : độ kéo joystick, -100..100 (thả tay = 0)
//   d.isPressed(nút)  : nút đang được giữ   (nút: WUD_BIT_CROSS, WUD_BIT_UP, ...)
//   d.wasPressed(nút) : nút vừa được nhấn
//   d.wasReleased(nút): nút vừa được thả
//
// Yêu cầu: thư viện WUD_Tournaments 0.7.0 trở lên, board ESP32.

#include <WUD_Tournaments.h>

// In tên những nút có trong "mask". Không có nút nào thì in chữ "none".
void printButtonNames(uint16_t mask, const char* none) {
  if (mask == 0) {
    Serial.print(none);
    return;
  }
  for (uint8_t i = 0; i < WUD_Data::BUTTON_COUNT; i++) {
    if (mask & (1 << i)) {
      Serial.print(WUD_Data::buttonName(i));   // ví dụ "CROSS", "UP"
      Serial.print(" ");
    }
  }
}

// In hướng và độ mạnh kéo joystick, ví dụ "keo LEN 85%".
void printJoystick(int x, int y) {
  Serial.printf("x = %d, y = %d  -> ", x, y);
  if (x == 0 && y == 0) {
    Serial.print("tha tay");
    return;
  }
  if (y > 0) Serial.printf("keo LEN %d%%  ", y);
  if (y < 0) Serial.printf("keo XUONG %d%%  ", -y);
  if (x > 0) Serial.printf("keo PHAI %d%%", x);
  if (x < 0) Serial.printf("keo TRAI %d%%", -x);
}

// In 1 bảng gồm toàn bộ dữ liệu đang nhận được.
void printData(const WUD_Data& d) {
  Serial.println("----------- Du lieu nhan duoc -----------");

  Serial.print("Ket noi     : ");
  Serial.println(d.connected ? "CO" : "KHONG (cho web ket noi...)");

  Serial.print("Joystick    : ");
  printJoystick(d.x, d.y);
  Serial.println();

  // 4 nút D-pad là bit 8..11 của d.buttons (WUD_BIT_UP, DOWN, LEFT, RIGHT).
  const uint16_t DPAD = WUD_BIT_UP | WUD_BIT_DOWN | WUD_BIT_LEFT | WUD_BIT_RIGHT;
  Serial.print("D-pad       : ");
  printButtonNames(d.buttons & DPAD, "(khong giu nut nao)");
  Serial.println();

  Serial.print("Nut dang giu: ");
  printButtonNames(d.buttons & ~DPAD, "(khong)");
  Serial.println();

  Serial.print("Vua nhan    : ");
  printButtonNames(d.pressed, "(khong)");
  Serial.println();

  Serial.print("Vua tha     : ");
  printButtonNames(d.released, "(khong)");
  Serial.println();
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  Car.setName("AA11"); // tên trên app: RC-Car-AA11
  Car.begin(0);
  Serial.println("Dang cho web ket noi voi RC-Car-AA11...");
}

void loop() {
  Car.update();                      // nhận dữ liệu mới từ web
  const WUD_Data& d = Car.data();    // toàn bộ dữ liệu vừa nhận

  // Chỉ in khi có gì đó thay đổi (joystick, nút, hoặc vừa kết nối / mất kết nối),
  // để Serial Monitor không bị tràn chữ.
  static bool lastConnected = false;
  if (d.changed || d.connected != lastConnected) {
    printData(d);
    lastConnected = d.connected;
  }
}
