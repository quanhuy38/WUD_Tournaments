#pragma once
// WUD_Tournaments — kết nối ESP32 với web gamepad NQFT qua Bluetooth và NHẬN dữ liệu điều khiển.
// Thư viện KHÔNG điều khiển động cơ: đọc Car.data() rồi tự viết phần chạy xe.
//
// Yêu cầu: board "esp32 by Espressif Systems" v3.x trở lên, thư viện NimBLE-Arduino v2.x.
// Dùng object có sẵn `Car`:
//
//   void setup() { Car.setName("AA11"); Car.begin(); }          // BLE
//            hoặc Car.beginSerial(Serial2, 16, 17);              // HC-05 / JDY-33
//   void loop()  { Car.update(); const WUD_Data& d = Car.data(); ... d.x, d.y, d.buttons ... }

#include "WUD_Protocol.h"
#include "WUD_Data.h"
#include "WUD_Car.h"
