#pragma once
// WUD_Tournaments — kết nối ESP32 hoặc Arduino (Uno / Nano / Mega) với web gamepad NQFT
// qua Bluetooth và NHẬN dữ liệu điều khiển.
// Thư viện KHÔNG điều khiển động cơ: đọc Car.data() rồi tự viết phần chạy xe.
//
// Dùng object có sẵn `Car`:
//   - ESP32 (BLE nội bộ):
//       void setup() { Car.setName("AA11"); Car.begin(); }
//   - ESP32 + MKE-M15 / HC-05 (UART):
//       void setup() { Car.setName("AA11"); Car.beginSerial(Serial2, 16, 17); }
//   - Arduino Uno / Nano + MKE-M15 / HC-05 (cắm thẳng D0/D1):
//       void setup() { Car.setName("UNO1"); Car.beginSerial(Serial); }
//   - ESP8266 (NodeMCU / Wemos) + MKE-M15 / HC-05 (UART):
//       void setup() { Car.setName("8266"); Car.beginSerial(Serial); }
//   - Vòng lặp (giống nhau trên cả ESP32 và Arduino):
//       void loop()  { Car.update(); const CarData& d = Car.data(); ... d.x, d.y, d.buttons ... }

#include "WUD_Protocol.h"
#include "WUD_Data.h"
#include "WUD_Car.h"
