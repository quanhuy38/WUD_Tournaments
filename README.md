# WUD_Tournaments

Thư viện Arduino cho xe RC dùng ESP32, kết nối với web gamepad NQFT qua Bluetooth.

Thư viện **chỉ nhận dữ liệu** từ tay cầm (joystick, D-pad, các nút). Thư viện **không điều khiển động cơ**: thí sinh tự viết code chạy từng bánh bằng `digitalWrite` và `analogWrite`.

- Đặt tên Bluetooth `RC-Car-AA11`, LED báo trạng thái kết nối
- Kết nối bằng BLE của ESP32, hoặc module Bluetooth Classic (HC-05, HC-06, JDY-33)
- Đọc joystick (độ kéo −100..100), 4 nút D-pad, 8 nút với `isPressed` / `wasPressed` / `wasReleased`
- Failsafe: mất tín hiệu 500 ms hoặc mất kết nối thì thả mọi nút, joystick về 0
- Báo PWM thật của 4 bánh lên web bằng `Car.reportPwm(...)`

## Yêu cầu

- Board: **esp32 by Espressif Systems v3.x trở lên** (đã thử với 4.0.0)
- Thư viện: **NimBLE-Arduino v2.x** (Library Manager tự cài kèm)
- Giao thức **v8** (`docs/protocol.md` trong repo NQFT)

## Bắt đầu nhanh

```cpp
#include <WUD_Tournaments.h>

void setup() {
  Serial.begin(115200);
  Car.setName("AA11");   // tên trên app: RC-Car-AA11
  Car.begin();           // BLE. Car.begin(0) = không in dữ liệu nhận được ra Serial
}

void loop() {
  Car.update();                      // bắt buộc, đầu mỗi vòng loop()
  const CarData& d = Car.data();     // toàn bộ dữ liệu vừa nhận

  if (d.y > 0)                 { /* joystick kéo LÊN, d.y = 1..100 */ }
  if (d.isPressed(BTN_UP))     { /* đang giữ nút LÊN của D-pad */ }
  if (d.wasPressed(BTN_CROSS)) { /* vừa nhấn ✕, chạy đúng 1 lần */ }
}
```

Ví dụ đầy đủ: **File → Examples → WUD_Tournaments**

| Ví dụ | Nội dung | Phần cứng |
|---|---|---|
| `ReceiveData` | Khung nhận gói CONTROL: joystick, 8 nút, D-pad, mức tốc độ, mỗi phần in ra Serial; có sẵn dòng `wasPressed` / `wasReleased` dạng comment | Chỉ ESP32 |
| `ButtonControl` | Khung 8 nút: △ tiến, ✕ lùi, nút quẹo xoay, FUNC1/FUNC2 đổi tốc độ | ESP32 + 2 L298N |
| `DriveCar` | Lái xe bằng joystick hoặc D-pad: tiến, lùi, xoay trái, xoay phải | ESP32 + 2 L298N |

## Việc cần làm: bắt buộc và tùy chọn

### Bắt buộc

| Việc | Cách làm |
|---|---|
| Cài board | **esp32 by Espressif Systems v3.x trở lên** (Board Manager) |
| Cài thư viện phụ thuộc | **NimBLE-Arduino v2.x**. Cần cả khi chỉ dùng HC-05 |
| Include | `#include <WUD_Tournaments.h>`. Object `Car` có sẵn, không cần tạo |
| Khởi động kết nối | Trong `setup()`, chọn **một**: `Car.begin()` (BLE) hoặc `Car.beginSerial(Serial2, 16, 17)` (HC-05 / JDY-33; trên web chọn Cài đặt → Kiểu kết nối → Bluetooth Classic) |
| Gọi `Car.update()` | Đầu mỗi vòng `loop()`. Không dùng `delay()` dài: quá 500 ms không có gói mới là failsafe |
| Đọc dữ liệu | `const CarData& d = Car.data();` rồi dùng `d.x`, `d.y`, `d.isPressed(...)`... |

### Nên làm (an toàn)

| Việc | Cách làm |
|---|---|
| Dừng động cơ khi mất tín hiệu | `if (!d.connected \|\| d.failsafe) { dừng 4 bánh }`. Thư viện chỉ đưa `x = y = 0` và thả mọi nút, **không tự tắt động cơ** |
| PWM = 0 lúc khởi động | `analogWrite(EN, 0)` cho cả 4 chân EN trong `setup()`, để xe không giật khi bật nguồn |

### Tùy chọn

| Việc | Cách làm | Không làm thì |
|---|---|---|
| Đặt tên | `Car.setName("AB12")` **trước** `begin()`. Đúng 4 ký tự: 2 chữ A–Z + 2 số 0–9 (chữ thường tự đổi thành chữ hoa). Chỉ đưa 4 ký tự, không viết `RC-Car-`. Nhiều xe cùng lúc nên đặt tên khác nhau | Tên lấy từ MAC, ví dụ `RC-Car-3F2A`. Sai định dạng: trả `false`, in lý do ra Serial, giữ tên MAC |
| Khai báo chân và PWM động cơ | Xem mục [Điều khiển động cơ](#điều-khiển-động-cơ-thí-sinh-tự-viết). `analogWriteFrequency` / `analogWriteResolution` cũng tùy chọn | Xe không chạy (thư viện không điều khiển động cơ). Core dùng PWM mặc định 8 bit (0..255) |
| Xem log | `Serial.begin(115200)` trong `setup()` | Không thấy log |
| Tắt log dữ liệu nhận được | `Car.begin(0)` | In `[CMD]`, `[BTN]` mỗi khi đổi. Thông báo kết nối / failsafe vẫn in |
| Đổi nơi in / tắt hẳn log | `Car.setLog(&Serial1)` / `Car.setLog(nullptr)` | In ra `Serial` |
| Báo PWM thật lên web | `Car.reportPwm(fl, fr, bl, br)` mỗi khi đổi PWM | Ô FL / FR / RL / RR trên web hiện "—" |
| Đo pin | `Car.setBatteryPin(pin, ratio)` | Không báo pin (gửi 0 mV) |
| Callback | `onChange`, `onConnect`, `onDisconnect`, `onConfigChange` | Tự kiểm tra trong `loop()` |
| Dùng "Lưu vào xe" | Đọc `d.config`, `d.configChanged` | Thông số vẫn được lưu flash nhưng không có tác dụng |
| Nút KIỂM TRA bánh | Đọc `d.testActive`, `d.testWheel`, `d.testSpeed` rồi tự chạy bánh đó | Nút KIỂM TRA trên web không làm gì |
| Mức tốc độ | Đọc `d.speedPwm` (chỉ có nghĩa ở chế độ TEST) | Luôn 255 |
| LED trạng thái | Không cần làm gì: thư viện tự dùng `STATUS_LED_PIN` | |

## Kết nối

Mọi hàm gọi qua object có sẵn `Car`.

| Hàm | Mô tả |
|---|---|
| `bool setName("AA11")` | 2 chữ A–Z + 2 số → `RC-Car-AA11`. Chữ thường tự đổi thành chữ hoa. Gọi **trước** `begin()`. Sai định dạng → `false`, giữ tên mặc định lấy từ MAC. Không bắt buộc. Với HC-05: danh sách Bluetooth của điện thoại hiện tên của module, còn tên này hiện trên web sau khi kết nối |
| `bool begin(debugMode)` | Bật BLE và phát sóng. `debugMode` không bắt buộc: 1 (mặc định) in dữ liệu nhận được (`[CMD]`, `[BTN]`) ra Serial, 0 = không in |
| `bool beginSerial(port, rxPin, txPin, baud, debugMode)` | Dùng **thay cho** `begin()` khi xe gắn module Bluetooth Classic qua UART. Ví dụ `Car.beginSerial(Serial2, 16, 17)`: chân 16 nối TX của module, chân 17 nối RX của module, baud mặc định 9600. Trên web chọn Cài đặt → Kiểu kết nối → Bluetooth Classic |
| `update()` | Đọc dữ liệu mới, kiểm tra failsafe, gửi telemetry, chớp LED. Gọi ở đầu mỗi `loop()` |
| `data()` | Toàn bộ dữ liệu nhận được (kiểu `CarData`, xem bên dưới) |
| `name()` | Tên đang phát |
| `onConnect(cb)` / `onDisconnect(cb)` | Hàm được gọi khi vừa kết nối / vừa mất kết nối |
| `onChange(cb)` | Hàm được gọi khi joystick hoặc nút thay đổi |
| `onConfigChange(cb)` | Hàm được gọi khi web gửi thông số "Lưu vào xe" mới |

Đèn LED báo trạng thái ở chân `STATUS_LED_PIN` (`LED_BUILTIN` của board, không có thì GPIO2):

| LED | Trạng thái |
|---|---|
| Nháy chậm (0,5 s) | Chờ kết nối |
| Nháy nhanh (0,1 s) | Đã kết nối nhưng không có lệnh (failsafe) |
| Sáng liên tục | Đang nhận lệnh |

## Dữ liệu nhận được: `CarData`

```cpp
const CarData& d = Car.data();
```

### Kết nối

| Trường | Ý nghĩa |
|---|---|
| `d.connected` | `true` = đang kết nối với web |
| `d.failsafe` | `true` = quá 500 ms không có lệnh mới. Khi đó `x = y = 0`, mọi nút coi như thả. **Code của bạn nên dừng động cơ** |
| `d.classic` | `true` = đang dùng Bluetooth Classic (`beginSerial`) |
| `d.changed` | `true` nếu lần `update()` này joystick hoặc nút khác lần trước |
| `d.packets`, `d.lastPacketMs` | Tổng số gói đã nhận, `millis()` lúc nhận gói gần nhất |

### Gói CONTROL

Web gửi 30 lần/giây, 6 byte `[seq, y, x, flags, speedPwm, dpad]`. `Car.update()` giải mã vào:

| Byte | Trường |
|---|---|
| 0 `seq` | `d.seq`: số thứ tự gói 0..255 |
| 1 `y`, 2 `x` | `d.y`, `d.x`: joystick (xem bên dưới) |
| 3 `flags` | `d.buttons` bit 0..7: 8 nút |
| 4 `speedPwm` | `d.speedPwm`: PWM của mức Chậm / Vừa / Nhanh = 140 / 200 / 255. Chỉ chế độ TEST trên web; thường = 255 |
| 5 `dpad` | `d.buttons` bit 8..11: 4 nút D-pad |

### Joystick

Độ kéo từ −100 đến 100, kéo càng xa số càng lớn, thả tay = 0. Khi lái bằng D-pad thì `x = y = 0`.

| Trường | Dương | Âm |
|---|---|---|
| `d.y` | Kéo LÊN (tiến) | Kéo XUỐNG (lùi) |
| `d.x` | Kéo PHẢI | Kéo TRÁI |

Đổi độ kéo sang PWM 0..255: `int pwm = abs(d.y) * 255 / 100;`

### Nút

| Hằng | Nút trên tay cầm |
|---|---|
| `BTN_UP`, `BTN_DOWN`, `BTN_LEFT`, `BTN_RIGHT` | 4 nút D-pad (khi chọn lái bằng D-pad) |
| `BTN_TRIANGLE`, `BTN_CROSS`, `BTN_SQUARE`, `BTN_CIRCLE` | Cụm 4 nút △ ✕ □ ○ bên phải |
| `BTN_FUNC1`, `BTN_FUNC2` | 2 nút ở giữa |
| `BTN_TURN_LEFT`, `BTN_TURN_RIGHT` | Nút quẹo, chỉ hiện khi web chọn bánh Omni / Mecanum |

| Hàm | Đúng khi | Dùng cho |
|---|---|---|
| `d.isPressed(BTN_...)` | Đang giữ | Hành động kéo dài (giữ để chạy) |
| `d.wasPressed(BTN_...)` | Vừa nhấn, đúng **một** vòng `loop()` | Hành động một lần (sút) |
| `d.wasReleased(BTN_...)` | Vừa thả, đúng **một** vòng `loop()`. Failsafe cũng tính là thả | Dừng, thu cơ cấu về |

Ngoài ra: `d.buttons` (mọi nút đang giữ, mỗi bit 1 nút), `d.pressed`, `d.released` (các nút vừa nhấn / vừa thả), `CarData::buttonName(i)` (tên nút theo số bit, ví dụ `"CROSS"`).

### Thông số "Lưu vào xe": `d.config`

Web gửi xuống khi bấm **Lưu vào xe** trong Cài đặt; thư viện lưu vào flash (còn sau khi tắt nguồn). Thư viện **chỉ lưu**, dùng hay không là việc của code bạn. `d.configChanged = true` đúng lần `update()` vừa nhận thông số mới.

| Trường | Ý nghĩa | Phạm vi | Mặc định |
|---|---|---|---|
| `d.config.trim[4]` | Bù công suất từng bánh FL, FR, BL, BR | 0–100 % | 100 |
| `d.config.minPwm` | PWM tối thiểu khi bánh đang quay | 0–255 | 0 |
| `d.config.invertMask` | Đảo chiều: bit 0–3 = FL, FR, BL, BR | | 0 |
| `d.config.turnSpeed` | Tốc độ xoay khi giữ nút quẹo | 0–100 % | 100 |
| `d.config.customMatrix`, `d.config.matrix[3][4]` | Ma trận hướng [Tiến, Ngang, Xoay][FL, FR, BL, BR], mỗi ô −1 / 0 / 1 | | |

### Chạy thử từng bánh (nút KIỂM TRA trên web)

| Trường | Ý nghĩa |
|---|---|
| `d.testActive` | Web đang giữ nút KIỂM TRA |
| `d.testWheel` | Bánh cần chạy thử: 0 = FL, 1 = FR, 2 = BL, 3 = BR; `TEST_STOP` = không thử |
| `d.testSpeed` | Tốc độ muốn chạy thử, −100..100 |

Thư viện chỉ báo yêu cầu, không chạy bánh: code của bạn phải tự chạy bánh `d.testWheel` khi `d.testActive = true`.

## Điều khiển động cơ (thí sinh tự viết)

Ví dụ cho 1 bánh nối vào L298N. **Rút jumper ENA / ENB** để chân EN chỉnh được tốc độ.

```cpp
const int FL_IN1 = 32;   // chiều quay
const int FL_IN2 = 33;
const int FL_EN  = 25;   // PWM tốc độ

void setup() {
  pinMode(FL_IN1, OUTPUT);
  pinMode(FL_IN2, OUTPUT);
  analogWriteFrequency(FL_EN, 1000);  // tùy chọn: tần số PWM 1 kHz (L298N chạy tốt 1–5 kHz)
  analogWriteResolution(FL_EN, 8);    // tùy chọn: 8 bit = 0..255
  analogWrite(FL_EN, 0);              // nên có: đứng yên lúc khởi động
  // ... Car.setName(...), Car.begin() ...
}

// Tiến với tốc độ 200
digitalWrite(FL_IN1, HIGH);  digitalWrite(FL_IN2, LOW);   analogWrite(FL_EN, 200);
// Lùi
digitalWrite(FL_IN1, LOW);   digitalWrite(FL_IN2, HIGH);  analogWrite(FL_EN, 200);
// Dừng
digitalWrite(FL_IN1, LOW);   digitalWrite(FL_IN2, LOW);   analogWrite(FL_EN, 0);
```

Bánh nào quay ngược khi xe chạy tiến: đảo HIGH / LOW của bánh đó trong code, hoặc đổi 2 dây motor.

Chọn chân:

- Không dùng 6–11 (flash) và 34–39 (chỉ nhập được).
- Hạn chế 0, 2, 12, 15 (chân khởi động). GPIO2 để cho LED báo trạng thái.
- Dùng `beginSerial(Serial2, 16, 17)` thì để dành 16, 17 cho module Bluetooth.

### Báo PWM lên web

Sau khi đặt PWM cho động cơ, gọi `Car.reportPwm(fl, fr, bl, br)` để web hiện 4 số ở ô FL / FR / RL / RR. Mỗi giá trị từ −255 đến 255: dương = bánh quay tiến, âm = lùi, 0 = đứng. Chưa gọi lần nào thì web hiện "—".

```cpp
Car.reportPwm(200, 200, 200, 200);     // tiến
Car.reportPwm(-200, 200, -200, 200);   // xoay trái tại chỗ
```

## Khác

| Hàm | Mô tả |
|---|---|
| `setBatteryPin(pin, ratio)` | Đo pin qua cầu phân áp, gửi về web. `ratio = (R1 + R2) / R2` |
| `setLog(&Serial)` / `setLog(nullptr)` | Nơi in log, hoặc tắt log |

## Lưu ý

- Luôn gọi `Car.update()` ở đầu `loop()`. Không dùng `delay()` dài: xe sẽ phản hồi chậm và dễ bị failsafe.
- Luôn dừng động cơ khi `!d.connected || d.failsafe`.
- Lần đầu chạy thử nên kê xe lên cao để bánh quay tự do.
- Từ bản 0.8.0 các tên đã bỏ tiền tố `WUD_`: `WUD_BIT_UP` → `BTN_UP`, `WUD_Data` → `CarData`, `WUD_Config` → `CarConfig`, `WUD_LED_PIN` → `STATUS_LED_PIN`. Code viết cho bản cũ cần đổi tên theo.
