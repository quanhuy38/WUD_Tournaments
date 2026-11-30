// ButtonControl — khung nhận tín hiệu 8 nút từ web gamepad NQFT.
// Mỗi nút có 1 chỗ để viết code; hiện chỉ in ra Serial Monitor (115200 baud) nút vừa nhận.
//
// d.wasPressed(bit)  : true đúng 1 vòng loop() lúc vừa nhấn
// (Ngoài ra có d.isPressed(bit) = đang giữ, d.wasReleased(bit) = vừa thả.)
//
// Yêu cầu: thư viện WUD_Tournaments 0.7.0 trở lên, board ESP32.
// 4 nút D-pad (WUD_BIT_UP / DOWN / LEFT / RIGHT): xem ví dụ DriveCar.

#include <WUD_Tournaments.h>

void setup() {
  Serial.begin(115200);
  Car.setName("AA11"); //tên trên app: RC-Car-AA11
  Car.begin(0);
}

void loop() {
  Car.update();
  const WUD_Data& d = Car.data();

  // ===== 2 nút giữa =====
  if (d.wasPressed(WUD_BIT_FUNC1)) {
    Serial.println("FUNC1");
  }
  if (d.wasPressed(WUD_BIT_FUNC2)) {
    Serial.println("FUNC2");
  }

  // ===== 4 nút bên phải =====
  if (d.wasPressed(WUD_BIT_TRIANGLE)) {
    Serial.println("TRIANGLE");
  }
  if (d.wasPressed(WUD_BIT_CROSS)) {
    Serial.println("CROSS");
  }
  if (d.wasPressed(WUD_BIT_SQUARE)) {
    Serial.println("SQUARE");
  }
  if (d.wasPressed(WUD_BIT_CIRCLE)) {
    Serial.println("CIRCLE");
  }

  // ===== 2 nút quẹo (chỉ hiện trên web khi bánh Omni / Mecanum) =====
  if (d.wasPressed(WUD_BIT_TURN_LEFT)) {
    Serial.println("TURN_LEFT");
  }
  if (d.wasPressed(WUD_BIT_TURN_RIGHT)) {
    Serial.println("TURN_RIGHT");
  }
}
