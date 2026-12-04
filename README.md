# WUD_Tournaments

Thư viện Arduino cho xe RC dùng **ESP32** hoặc **Arduino Uno / Nano / Mega (AVR)**, kết nối với web gamepad NQFT qua Bluetooth.

Thư viện **chỉ nhận dữ liệu** từ tay cầm (joystick, D-pad, các nút). Thư viện **không điều khiển động cơ**: thí sinh tự viết code chạy từng bánh bằng `digitalWrite` và `analogWrite`.

- Đặt tên Bluetooth 4 ký tự bất kỳ: `RC-Car-AA11` (và tự gắn `RC-Car-AA11-SPP` cho mạch MKE-M15 / JDY-33), LED báo trạng thái kết nối
- Kết nối bằng BLE nội bộ của ESP32, hoặc module Bluetooth UART (**MKE-M15 / JDY-33** chạy được cả BLE lẫn Classic, **HC-05 / HC-06** Classic)
- Đọc joystick (độ kéo −100..100), 4 nút D-pad, 8 nút với `isPressed` / `wasPressed` / `wasReleased`
- Failsafe: mất tín hiệu 500 ms hoặc mất kết nối thì thả mọi nút, joystick về 0
- Báo PWM thật của 4 bánh lên web bằng `Car.reportPwm(...)`

## Yêu cầu

- **ESP32:** board **esp32 by Espressif Systems v3.x trở lên** (đã thử với 4.0.0) + thư viện **NimBLE-Arduino v2.x** (Library Manager tự cài kèm)
- **Arduino Uno / Nano / Mega (AVR):** board **Arduino AVR Boards** có sẵn (không cần NimBLE) + module Bluetooth UART (MKE-M15 / JDY-33 hoặc HC-05 / HC-06)
- Giao thức **v8** (`docs/protocol.md` trong repo NQFT)

## Bắt đầu nhanh

**ESP32 (BLE nội bộ):**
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

**Arduino Uno / Nano (MKE-M15 / HC-05 cắm thẳng `D0 / D1`):**
```cpp
#include <WUD_Tournaments.h>

void setup() {
  Car.setName("UNO1");           // 4 ký tự -> BLE: RC-Car-UNO1, SPP: RC-Car-UNO1-SPP
  Car.beginSerial(Serial, 9600); // dùng thẳng D0/D1 (rút module khi Upload, nạp xong cắm lại + Reset)
}

void loop() {
  Car.update();
  const CarData& d = Car.data();
  // Đọc d.x, d.y, d.isPressed(...), d.wasPressed(...) giống hệt ESP32
}
```

Ví dụ đầy đủ: **File → Examples → WUD_Tournaments** (chia 2 thư mục **ESP32** và **Arduino**):

| Ví dụ | Nội dung | Bản |
|---|---|---|
| `ESP32/ReceiveData` · `Arduino/ReceiveData` | Khung nhận gói CONTROL: joystick, 8 nút, D-pad, mức tốc độ, in ra Serial Monitor *(ESP32: `115200` · Arduino: `9600`, tắt telemetry nhị phân)* | Chỉ board (+ MKE-M15 cho Arduino) |
| `ESP32/ButtonControl` · `Arduino/ButtonControl` | Khung 8 nút: △ tiến, ✕ lùi, nút quẹo xoay, FUNC1/FUNC2 đổi tốc độ *(Arduino dùng `D0/D1` truyền nhị phân + `reportPwm`, không in chữ ra Serial Monitor)* | Board + 2 L298N |
| `ESP32/DriveCar` · `Arduino/DriveCar` | Lái xe bằng joystick hoặc D-pad: tiến, lùi, xoay trái, xoay phải *(Arduino dùng `D0/D1` truyền nhị phân + `reportPwm`, không in chữ ra Serial Monitor)* | Board + 2 L298N |

## Việc cần làm: bắt buộc và tùy chọn

### Bắt buộc

| Việc | Cách làm |
|---|---|
| Cài board | **ESP32:** `esp32 by Espressif Systems` v3.x trở lên (Board Manager). **Arduino:** `Arduino AVR Boards` có sẵn |
| Cài thư viện phụ thuộc | **ESP32:** `NimBLE-Arduino` v2.x (Library Manager tự cài kèm). **Arduino AVR:** không cần NimBLE |
| Include | `#include <WUD_Tournaments.h>`. Object `Car` có sẵn, không cần tạo |
| Khởi động kết nối | Trong `setup()`, chọn **một**:<br>• ESP32 BLE nội bộ: `Car.begin()`<br>• ESP32 + MKE-M15 / HC-05: `Car.beginSerial(Serial2, 16, 17)`<br>• Arduino Uno / Nano + MKE-M15 / HC-05 (D0/D1): `Car.beginSerial(Serial, 9600)` |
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
| Đặt tên | `Car.setName("AB12")` **trước** `begin()` / `beginSerial()`. Đúng **4 ký tự ASCII bất kỳ** (không viết `RC-Car-`). Dùng với MKE-M15 sẽ tự đổi tên BLE thành `RC-Car-AB12` và SPP thành `RC-Car-AB12-SPP` | ESP32 dùng MAC (ví dụ `RC-Car-3F2A`); Arduino dùng `RC-Car-UNO1` (không đổi tên MKE-M15). Sai độ dài: trả `false`, giữ tên mặc định |
| Khai báo chân và PWM động cơ | Xem mục [Điều khiển động cơ](#điều-khiển-động-cơ-thí-sinh-tự-viết). Không cần `analogWriteFrequency` / `analogWriteResolution` (cả ESP32 lẫn Uno mặc định 8 bit `0..255`) | Xe không chạy (thư viện không điều khiển động cơ) |
| Xem log (ESP32) | `Serial.begin(115200)` trong `setup()` | Không thấy log |
| Tắt log dữ liệu nhận được | `Car.begin(0)` | In `[CMD]`, `[BTN]` mỗi khi đổi. Thông báo kết nối / failsafe vẫn in |
| Đổi nơi in / tắt hẳn log | `Car.setLog(&Serial1)` / `Car.setLog(nullptr)` | In ra `Serial` (tự tắt nếu `beginSerial` dùng chính `Serial` trên D0/D1) |
| Xem Serial Monitor trên Uno (D0/D1) | Gọi `Car.setTelemetryEnabled(false)` và mở Serial Monitor `9600 baud` (như ví dụ `Arduino/ReceiveData`) | Gói nhị phân `HELLO`/`TELEMETRY` gửi ra D1 sẽ hiện ký tự lạ trên Serial Monitor |
| Báo PWM thật lên web | `Car.reportPwm(fl, fr, bl, br)` mỗi khi đổi PWM | Ô FL / FR / RL / RR trên web hiện "—" |
| Đo pin | `Car.setBatteryPin(pin, ratio)` | Không báo pin (gửi 0 mV) |
| Callback | `onChange`, `onConnect`, `onDisconnect`, `onConfigChange` | Tự kiểm tra trong `loop()` |
| Dùng "Lưu vào xe" | Đọc `d.config`, `d.configChanged` | Thông số vẫn được lưu vào flash (ESP32) / EEPROM (Arduino) nhưng không có tác dụng |
| Nút KIỂM TRA bánh | Đọc `d.testActive`, `d.testWheel`, `d.testSpeed` rồi tự chạy bánh đó | Nút KIỂM TRA trên web không làm gì |
| Mức tốc độ | Đọc `d.speedPwm` (chỉ có nghĩa ở chế độ TEST) | Luôn 255 |
| LED trạng thái | Không cần làm gì: thư viện tự dùng `STATUS_LED_PIN` (`LED_BUILTIN` / GPIO2) | |

## Kết nối

Mọi hàm gọi qua object có sẵn `Car`.

| Hàm | Mô tả |
|---|---|
| `bool setName("AA11")` | Đúng **4 ký tự ASCII bất kỳ** → `RC-Car-AA11`. Gọi **trước** `begin()` / `beginSerial()`. Sai độ dài → `false`, giữ tên mặc định. Khi dùng `beginSerial()` với MKE-M15, tự gọi `setMkeName()` để đổi tên BLE (`RC-Car-AA11`) và SPP (`RC-Car-AA11-SPP`) |
| `bool begin(debugMode)` | *(Chỉ ESP32)* Bật BLE nội bộ và phát sóng. `debugMode` không bắt buộc: 1 (mặc định) in dữ liệu nhận được (`[CMD]`, `[BTN]`) ra Serial, 0 = không in |
| `bool beginSerial(port, baud, debugMode)` | Dùng cho Arduino (Uno/Nano/Mega) hoặc ESP32: mở `HardwareSerial` ở tốc độ `baud` (mặc định 9600), ví dụ `Car.beginSerial(Serial, 9600)`. Cũng hỗ trợ `Car.beginSerial(stream)` cho `SoftwareSerial` đã `.begin()` trước. Nếu đã gọi `Car.setName("UNO1")`, tự gọi `setMkeName` đổi tên MKE-M15 |
| `bool beginSerial(port, rxPin, txPin, baud, debugMode)` | *(Chỉ ESP32)* Mở `Serial2` với cặp chân RX/TX tùy chọn, ví dụ `Car.beginSerial(Serial2, 16, 17)` |
| `bool setMkeName("AA11")` | Đổi tên phát cho mạch MKE-M15 (JDY-33) bằng lệnh AT. Đúng **4 ký tự ASCII** bất kỳ: tự ghép thành BLE `RC-Car-AA11` và SPP `RC-Car-AA11-SPP`. Gọi **sau** `beginSerial()` khi mạch chưa kết nối. Khớp tên cũ rồi thì tự bỏ qua |
| `void setTelemetryEnabled(on)` | Bật / tắt gửi ngược gói nhị phân `HELLO`/`TELEMETRY` qua UART (mặc định `true`). Đặt `false` khi cắm MKE-M15 vào `D0/D1` trên Uno mà muốn xem Serial Monitor sạch chữ |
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
| `d.classic` | `true` = đang dùng Bluetooth UART (`beginSerial`: MKE-M15 BLE/SPP hoặc HC-05) |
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

Web gửi xuống khi bấm **Lưu vào xe** trong Cài đặt; thư viện lưu vào flash (ESP32) hoặc EEPROM (Arduino AVR) nên còn nguyên sau khi tắt nguồn. Thư viện **chỉ lưu**, dùng hay không là việc của code bạn. `d.configChanged = true` đúng lần `update()` vừa nhận thông số mới.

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

Ví dụ cho 1 bánh nối vào L298N. **Rút jumper ENA / ENB** để chân EN chỉnh được tốc độ. Cả ESP32 (core v3.x+) và Arduino Uno đều dùng `analogWrite(EN, 0..255)` mặc định 8 bit (ESP32 mặc định sẵn `1000 Hz`, không cần gọi `analogWriteFrequency` / `analogWriteResolution`).

```cpp
// Ví dụ chân trên ESP32 (trên Uno dùng ví dụ: IN1=7, IN2=8, EN=5)
const int FL_IN1 = 32;   // chiều quay
const int FL_IN2 = 33;
const int FL_EN  = 25;   // PWM tốc độ

void setup() {
  pinMode(FL_IN1, OUTPUT);
  pinMode(FL_IN2, OUTPUT);
  pinMode(FL_EN, OUTPUT);
  analogWrite(FL_EN, 0);              // nên có: đứng yên lúc khởi động
  // ... Car.setName("AA11"); Car.begin();  (hoặc Car.beginSerial(Serial, 9600); trên Uno)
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

- **ESP32:** không dùng 6–11 (flash) và 34–39 (chỉ nhập); hạn chế 0, 2, 12, 15 (chân khởi động; GPIO2 là LED báo trạng thái); nếu dùng `beginSerial(Serial2, 16, 17)` thì để dành 16, 17 cho module Bluetooth.
- **Arduino Uno / Nano:** `D0 (RX)` / `D1 (TX)` cho module Bluetooth MKE-M15 / HC-05 (`TX module → D0`, `RX module → D1`); dùng 4 chân PWM cứng `D5, D6, D9, D10` cho `EN` của 4 bánh; `D13` là LED báo trạng thái (`LED_BUILTIN`).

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
- **Khi cắm MKE-M15 / HC-05 vào `D0 / D1` trên Arduino Uno / Nano:**
  - Rút module ra khỏi `D0/D1` (hoặc gạt công tắc UART) trước khi bấm **Upload**, nạp xong cắm lại rồi **bấm Reset** trên Arduino để tự đổi tên MKE-M15. Với HC-05 trần (không có mạch chuyển mức 3.3V/5V như MKE-M15), chân `RX` module phải nối qua cầu phân áp 1 kΩ / 2 kΩ.
  - **Về Serial Monitor:** hai ví dụ lái xe (`Arduino/DriveCar`, `Arduino/ButtonControl`) dùng cổng `Serial` (`D0/D1`, `9600 baud`) để trao đổi **gói nhị phân** (`HELLO` / `TELEMETRY` / `Car.reportPwm`) với MKE-M15 và **không in chữ ra Serial Monitor** — mở Serial Monitor ở `9600` hay `115200` sẽ thấy ký tự lạ nhị phân hoặc trống (đây là bình thường). Khi cần kiểm tra dữ liệu nhận được trên Serial Monitor, dùng ví dụ **`Arduino/ReceiveData`** (đã gọi `Car.setTelemetryEnabled(false)`) và mở Serial Monitor ở đúng **`9600 baud`**.
- Lần đầu chạy thử nên kê xe lên cao để bánh quay tự do.
- Từ bản **0.9.0**: hỗ trợ cả **Arduino AVR** (Uno / Nano / Mega) và **ESP32**; `Car.setName()` nhận 4 ký tự ASCII bất kỳ (tự gắn `RC-Car-`, và `-SPP` cho chế độ SPP của MKE-M15 qua `setMkeName`); ví dụ tách làm 2 thư mục `ESP32/` và `Arduino/`.
- Từ bản **0.8.0**: các tên đã bỏ tiền tố `WUD_`: `WUD_BIT_UP` → `BTN_UP`, `WUD_Data` → `CarData`, `WUD_Config` → `CarConfig`, `WUD_LED_PIN` → `STATUS_LED_PIN`. Code viết cho bản cũ cần đổi tên theo.
