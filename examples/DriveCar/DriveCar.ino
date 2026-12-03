// DriveCar — lái xe 4 bánh (2 module L298N) bằng web gamepad NQFT, cho cả JOYSTICK và D-PAD.
// Mỗi bánh được điều khiển trực tiếp bằng digitalWrite (chiều quay) và analogWrite (tốc độ).
// Mở Serial Monitor ở 115200 baud để xem.
//
// Trên web chọn cách lái ở Cài đặt -> Tay điều khiển:
//
// 1. JOYSTICK — gửi ĐỘ KÉO, từ -100 đến 100 (kéo càng xa số càng lớn, thả tay = 0):
//      d.y > 0 : kéo LÊN     (d.y = 100 là kéo hết cỡ)
//      d.y < 0 : kéo XUỐNG   (d.y = -100 là kéo hết cỡ)
//      d.x > 0 : kéo PHẢI
//      d.x < 0 : kéo TRÁI
//    Kéo chéo thì cả x lẫn y cùng khác 0; ví dụ này lấy theo hướng kéo nhiều hơn.
//
// 2. D-PAD — 4 NÚT, giống các nút △ ✕ □ ○ (khi lái bằng D-pad thì x = y = 0):
//      d.isPressed(BTN_UP)     : đang giữ LÊN
//      d.isPressed(BTN_DOWN)   : đang giữ XUỐNG
//      d.isPressed(BTN_LEFT)   : đang giữ TRÁI
//      d.isPressed(BTN_RIGHT)  : đang giữ PHẢI
//    Nút không có độ mạnh nhẹ: xe chạy với tốc độ TOC_DO_DPAD bên dưới.
//
// Yêu cầu: thư viện WUD_Tournaments 0.8.0 trở lên, board ESP32 (core esp32 v3.x trở lên).

#include <WUD_Tournaments.h>

// ======================= KHAI BÁO CHÂN ĐỘNG CƠ =======================
// Mỗi bánh nối vào 1 kênh của L298N:
//   IN1, IN2 : chọn chiều quay (chân IN1/IN2 hoặc IN3/IN4 của L298N)
//                IN1 = HIGH, IN2 = LOW  -> quay 1 chiều
//                IN1 = LOW,  IN2 = HIGH -> quay chiều ngược lại
//                IN1 = LOW,  IN2 = LOW  -> dừng
//   EN       : chân PWM chỉnh tốc độ (ENA hoặc ENB). RÚT jumper ENA/ENB trên L298N.
// Bánh nào quay ngược khi xe chạy tiến: đảo HIGH/LOW của bánh đó trong code, hoặc đổi 2 dây motor.
// Không dùng chân 6–11 (flash), 34–39 (chỉ nhập), 16–17 (để dành cho module HC-05),
// hạn chế 0, 2, 12, 15 (chân khởi động; GPIO2 là LED báo trạng thái).

// Bánh trước trái (FL)
const int FL_IN1 = 32;
const int FL_IN2 = 33;
const int FL_EN  = 25;
// Bánh trước phải (FR)
const int FR_IN1 = 26;
const int FR_IN2 = 27;
const int FR_EN  = 14;
// Bánh sau trái (BL)
const int BL_IN1 = 18;
const int BL_IN2 = 19;
const int BL_EN  = 13;
// Bánh sau phải (BR)
const int BR_IN1 = 21;
const int BR_IN2 = 22;
const int BR_EN  = 23;

// ======================= KHAI BÁO PWM =======================
// analogWrite(chân EN, giá trị): 0 = đứng, 255 = chạy hết tốc độ.
const int PWM_FREQ = 1000;  // tần số băm xung (Hz). L298N chạy tốt ở 1–5 kHz
const int PWM_BITS = 8;     // độ phân giải: 8 bit = 0..255
const int PWM_MAX  = 255;   // = 2^PWM_BITS - 1

const int TOC_DO_DPAD = 200;  // PWM khi lái bằng D-pad (0..255)

// =====================================================================

void setup() {
  Serial.begin(115200);

  // Chân chọn chiều: output
  pinMode(FL_IN1, OUTPUT);  pinMode(FL_IN2, OUTPUT);
  pinMode(FR_IN1, OUTPUT);  pinMode(FR_IN2, OUTPUT);
  pinMode(BL_IN1, OUTPUT);  pinMode(BL_IN2, OUTPUT);
  pinMode(BR_IN1, OUTPUT);  pinMode(BR_IN2, OUTPUT);

  // Chân PWM: đặt tần số và độ phân giải cho từng chân EN
  analogWriteFrequency(FL_EN, PWM_FREQ);  analogWriteResolution(FL_EN, PWM_BITS);
  analogWriteFrequency(FR_EN, PWM_FREQ);  analogWriteResolution(FR_EN, PWM_BITS);
  analogWriteFrequency(BL_EN, PWM_FREQ);  analogWriteResolution(BL_EN, PWM_BITS);
  analogWriteFrequency(BR_EN, PWM_FREQ);  analogWriteResolution(BR_EN, PWM_BITS);
  analogWrite(FL_EN, 0);
  analogWrite(FR_EN, 0);
  analogWrite(BL_EN, 0);
  analogWrite(BR_EN, 0);

  Car.setName("AA11"); // tên trên app: RC-Car-AA11. Không bắt buộc. Lưu ý phải viết theo cấu trúc chữ - chữ - số - số
  Car.begin(0);
}

void loop() {
  Car.update();
  const CarData& d = Car.data();

  // Chỉ xử lý khi có gì đó vừa đổi (độ kéo, nút), không cần làm lại mỗi vòng loop().
  if (!d.changed) return;

  // ===== Chọn hướng và tốc độ =====
  // huong: 'S' = dừng, 'F' = tiến, 'B' = lùi, 'L' = xoay trái, 'R' = xoay phải
  char huong = 'S';
  int tocDo = 0;  // 0..255

  // 1. JOYSTICK: độ kéo -100..100 -> PWM 0..255
  if (abs(d.y) >= abs(d.x)) {
    if (d.y > 0) { huong = 'F'; tocDo = d.y * PWM_MAX / 100; }
    if (d.y < 0) { huong = 'B'; tocDo = -d.y * PWM_MAX / 100; }
  } else {
    if (d.x > 0) { huong = 'R'; tocDo = d.x * PWM_MAX / 100; }
    if (d.x < 0) { huong = 'L'; tocDo = -d.x * PWM_MAX / 100; }
  }

  // 2. D-PAD: 4 nút, tốc độ cố định
  if (d.isPressed(BTN_UP))    { huong = 'F'; tocDo = TOC_DO_DPAD; }
  if (d.isPressed(BTN_DOWN))  { huong = 'B'; tocDo = TOC_DO_DPAD; }
  if (d.isPressed(BTN_LEFT))  { huong = 'L'; tocDo = TOC_DO_DPAD; }
  if (d.isPressed(BTN_RIGHT)) { huong = 'R'; tocDo = TOC_DO_DPAD; }

  // Mất kết nối / mất tín hiệu: luôn DỪNG xe
  if (!d.connected || d.failsafe) huong = 'S';

  // ===== Chạy từng bánh =====
  if (huong == 'F') {
    // TIẾN: 4 bánh quay tiến
    digitalWrite(FL_IN1, HIGH);  digitalWrite(FL_IN2, LOW);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, HIGH);  digitalWrite(FR_IN2, LOW);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, HIGH);  digitalWrite(BL_IN2, LOW);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, HIGH);  digitalWrite(BR_IN2, LOW);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(tocDo, tocDo, tocDo, tocDo);  // báo lên web: FL, FR, BL, BR (dương = tiến)
    Serial.printf("TIEN %d\n", tocDo);
  } else if (huong == 'B') {
    // LÙI: 4 bánh quay lùi
    digitalWrite(FL_IN1, LOW);  digitalWrite(FL_IN2, HIGH);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, LOW);  digitalWrite(FR_IN2, HIGH);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, LOW);  digitalWrite(BL_IN2, HIGH);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, LOW);  digitalWrite(BR_IN2, HIGH);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(-tocDo, -tocDo, -tocDo, -tocDo);  // âm = lùi
    Serial.printf("LUI %d\n", tocDo);
  } else if (huong == 'L') {
    // XOAY TRÁI tại chỗ: bánh trái lùi, bánh phải tiến
    digitalWrite(FL_IN1, LOW);   digitalWrite(FL_IN2, HIGH);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, HIGH);  digitalWrite(FR_IN2, LOW);   analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, LOW);   digitalWrite(BL_IN2, HIGH);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, HIGH);  digitalWrite(BR_IN2, LOW);   analogWrite(BR_EN, tocDo);
    Car.reportPwm(-tocDo, tocDo, -tocDo, tocDo);
    Serial.printf("XOAY TRAI %d\n", tocDo);
  } else if (huong == 'R') {
    // XOAY PHẢI tại chỗ: bánh trái tiến, bánh phải lùi
    digitalWrite(FL_IN1, HIGH);  digitalWrite(FL_IN2, LOW);   analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, LOW);   digitalWrite(FR_IN2, HIGH);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, HIGH);  digitalWrite(BL_IN2, LOW);   analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, LOW);   digitalWrite(BR_IN2, HIGH);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(tocDo, -tocDo, tocDo, -tocDo);
    Serial.printf("XOAY PHAI %d\n", tocDo);
  } else {
    // DỪNG: 4 bánh đứng yên
    digitalWrite(FL_IN1, LOW);  digitalWrite(FL_IN2, LOW);  analogWrite(FL_EN, 0);
    digitalWrite(FR_IN1, LOW);  digitalWrite(FR_IN2, LOW);  analogWrite(FR_EN, 0);
    digitalWrite(BL_IN1, LOW);  digitalWrite(BL_IN2, LOW);  analogWrite(BL_EN, 0);
    digitalWrite(BR_IN1, LOW);  digitalWrite(BR_IN2, LOW);  analogWrite(BR_EN, 0);
    Car.reportPwm(0, 0, 0, 0);
    Serial.println("DUNG");
  }
}
