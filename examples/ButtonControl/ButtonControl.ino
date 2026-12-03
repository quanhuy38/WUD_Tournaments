// ButtonControl — khung nhận tín hiệu 8 nút từ web gamepad NQFT, có sẵn phần khai báo động cơ + PWM.
// Mỗi nút có 1 chỗ để viết code; mở Serial Monitor (115200 baud) để xem nút vừa nhận.
// Mỗi bánh được điều khiển trực tiếp bằng digitalWrite (chiều quay) và analogWrite (tốc độ).
//
// d.wasPressed(bit)  : true đúng 1 vòng loop() lúc vừa nhấn
// d.isPressed(bit)   : true suốt lúc đang giữ
// d.wasReleased(bit) : true đúng 1 vòng loop() lúc vừa thả
//
// Ví dụ có sẵn:
//   FUNC1 / FUNC2  : giảm / tăng tốc độ (tocDo, 0..255)
//   TRIANGLE       : nhấn để chạy tiến
//   CROSS          : nhấn để chạy lùi
//   TURN_LEFT / TURN_RIGHT : nhấn để xoay tại chỗ
//   Thả nút chạy   : dừng
//   SQUARE / CIRCLE: chỉ in ra Serial, tự viết thêm
//
// Yêu cầu: thư viện WUD_Tournaments 0.8.0 trở lên, board ESP32 (core esp32 v3.x trở lên).
// 4 nút D-pad (BTN_UP / DOWN / LEFT / RIGHT): xem ví dụ DriveCar.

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

int tocDo = 200;             // tốc độ đang dùng (0..255), đổi bằng FUNC1 / FUNC2
const int BUOC_TOC_DO = 25;  // mỗi lần bấm FUNC1 / FUNC2 tăng / giảm bao nhiêu

bool dangChay = false;       // true khi có bánh đang quay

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

  // Nút chạy: thả hết các nút này thì xe dừng.
  const uint16_t NUT_CHAY = BTN_TRIANGLE | BTN_CROSS | BTN_TURN_LEFT | BTN_TURN_RIGHT;
  bool canDung = (d.released & NUT_CHAY) && !(d.buttons & NUT_CHAY);

  // Mất kết nối / mất tín hiệu: luôn DỪNG xe
  if (!d.connected || d.failsafe) canDung = dangChay;

  // ===== DỪNG: 4 bánh đứng yên =====
  if (canDung) {
    digitalWrite(FL_IN1, LOW);  digitalWrite(FL_IN2, LOW);  analogWrite(FL_EN, 0);
    digitalWrite(FR_IN1, LOW);  digitalWrite(FR_IN2, LOW);  analogWrite(FR_EN, 0);
    digitalWrite(BL_IN1, LOW);  digitalWrite(BL_IN2, LOW);  analogWrite(BL_EN, 0);
    digitalWrite(BR_IN1, LOW);  digitalWrite(BR_IN2, LOW);  analogWrite(BR_EN, 0);
    Car.reportPwm(0, 0, 0, 0);
    dangChay = false;
    Serial.println("Dung");
  }
  if (!d.connected || d.failsafe) return;

  // ===== 2 nút giữa: đổi tốc độ =====
  if (d.wasPressed(BTN_FUNC1)) {
    tocDo = constrain(tocDo - BUOC_TOC_DO, 0, PWM_MAX);
    Serial.printf("FUNC1: toc do = %d\n", tocDo);
  }
  if (d.wasPressed(BTN_FUNC2)) {
    tocDo = constrain(tocDo + BUOC_TOC_DO, 0, PWM_MAX);
    Serial.printf("FUNC2: toc do = %d\n", tocDo);
  }

  // ===== 4 nút bên phải =====
  if (d.wasPressed(BTN_TRIANGLE)) {
    // TIẾN: 4 bánh quay tiến
    digitalWrite(FL_IN1, HIGH);  digitalWrite(FL_IN2, LOW);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, HIGH);  digitalWrite(FR_IN2, LOW);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, HIGH);  digitalWrite(BL_IN2, LOW);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, HIGH);  digitalWrite(BR_IN2, LOW);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(tocDo, tocDo, tocDo, tocDo);  // báo lên web: FL, FR, BL, BR (dương = tiến)
    dangChay = true;
    Serial.println("TRIANGLE: tien");
  }
  if (d.wasPressed(BTN_CROSS)) {
    // LÙI: 4 bánh quay lùi
    digitalWrite(FL_IN1, LOW);  digitalWrite(FL_IN2, HIGH);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, LOW);  digitalWrite(FR_IN2, HIGH);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, LOW);  digitalWrite(BL_IN2, HIGH);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, LOW);  digitalWrite(BR_IN2, HIGH);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(-tocDo, -tocDo, -tocDo, -tocDo);  // âm = lùi
    dangChay = true;
    Serial.println("CROSS: lui");
  }
  if (d.wasPressed(BTN_SQUARE)) {
    Serial.println("SQUARE");
  }
  if (d.wasPressed(BTN_CIRCLE)) {
    Serial.println("CIRCLE");
  }

  // ===== 2 nút quẹo (chỉ hiện trên web khi bánh Omni / Mecanum) =====
  if (d.wasPressed(BTN_TURN_LEFT)) {
    // XOAY TRÁI tại chỗ: bánh trái lùi, bánh phải tiến
    digitalWrite(FL_IN1, LOW);   digitalWrite(FL_IN2, HIGH);  analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, HIGH);  digitalWrite(FR_IN2, LOW);   analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, LOW);   digitalWrite(BL_IN2, HIGH);  analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, HIGH);  digitalWrite(BR_IN2, LOW);   analogWrite(BR_EN, tocDo);
    Car.reportPwm(-tocDo, tocDo, -tocDo, tocDo);
    dangChay = true;
    Serial.println("TURN_LEFT: xoay trai");
  }
  if (d.wasPressed(BTN_TURN_RIGHT)) {
    // XOAY PHẢI tại chỗ: bánh trái tiến, bánh phải lùi
    digitalWrite(FL_IN1, HIGH);  digitalWrite(FL_IN2, LOW);   analogWrite(FL_EN, tocDo);
    digitalWrite(FR_IN1, LOW);   digitalWrite(FR_IN2, HIGH);  analogWrite(FR_EN, tocDo);
    digitalWrite(BL_IN1, HIGH);  digitalWrite(BL_IN2, LOW);   analogWrite(BL_EN, tocDo);
    digitalWrite(BR_IN1, LOW);   digitalWrite(BR_IN2, HIGH);  analogWrite(BR_EN, tocDo);
    Car.reportPwm(tocDo, -tocDo, tocDo, -tocDo);
    dangChay = true;
    Serial.println("TURN_RIGHT: xoay phai");
  }
}
