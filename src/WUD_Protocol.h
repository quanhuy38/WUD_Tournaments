#pragma once
// Giao thức BLE v8 — đồng bộ với web/src/protocol/constants.ts và docs/protocol.md.
// Đổi bất kỳ giá trị nào ở đây thì phải đổi cả bên web.

#include <stdint.h>

#define WUD_PROTOCOL_VERSION 8

#define WUD_SERVICE_UUID         "6e3a0001-8f5c-4b7a-9d2e-3c1f0a7b5e10"
#define WUD_CONTROL_CHAR_UUID    "6e3a0002-8f5c-4b7a-9d2e-3c1f0a7b5e10"
#define WUD_TELEMETRY_CHAR_UUID  "6e3a0003-8f5c-4b7a-9d2e-3c1f0a7b5e10"
#define WUD_CONFIG_CHAR_UUID     "6e3a0004-8f5c-4b7a-9d2e-3c1f0a7b5e10"
#define WUD_TEST_CHAR_UUID       "6e3a0005-8f5c-4b7a-9d2e-3c1f0a7b5e10"

#define WUD_DEVICE_NAME_PREFIX   "RC-Car-"

constexpr uint8_t WUD_CONTROL_PACKET_LEN   = 4;  // [seq, y, x, flags]
constexpr uint8_t WUD_CONTROL_SPEED_LEN    = 5;  // + [speedPwm]: PWM của mức (chỉ chế độ TEST; 0 = không có mức)
constexpr uint8_t WUD_CONTROL_FULL_LEN     = 6;  // v8: + [dpad]: 4 nút D-pad, bit 0..3 = LÊN, XUỐNG, TRÁI, PHẢI
constexpr uint8_t WUD_TELEMETRY_PACKET_LEN = 4;  // [mV lo, mV hi, status, lastSeq]
constexpr uint8_t WUD_TELEMETRY_PWM_LEN    = 9;  // v7: + [|PWM| FL, FR, BL, BR, chiều (bit i = bánh i lùi)]
constexpr uint8_t WUD_CONFIG_PACKET_LEN    = 12; // v2, xem WUD_Config (v1 cũ = 8 byte, vẫn đọc được)
constexpr uint8_t WUD_CONFIG_V1_LEN        = 8;
constexpr uint8_t WUD_CONFIG_VERSION       = 2;
constexpr uint8_t WUD_TEST_PACKET_LEN      = 2;  // [bánh 0..3 hoặc 0xFF = dừng, tốc độ int8 -100..100]
constexpr uint8_t WUD_TEST_STOP            = 0xFF;

// Byte flags: mỗi bit = 1 nút đang giữ.
constexpr uint8_t WUD_BIT_FUNC1      = 1 << 0;  // nút giữa
constexpr uint8_t WUD_BIT_FUNC2      = 1 << 1;  // nút giữa
constexpr uint8_t WUD_BIT_SQUARE     = 1 << 2;  // □ cụm phải
constexpr uint8_t WUD_BIT_CIRCLE     = 1 << 3;  // ○ cụm phải
constexpr uint8_t WUD_BIT_TRIANGLE   = 1 << 4;  // △ cụm phải
constexpr uint8_t WUD_BIT_CROSS      = 1 << 5;  // ✕ cụm phải
constexpr uint8_t WUD_BIT_TURN_LEFT  = 1 << 6;  // quẹo trái (chỉ hiện khi MECANUM/OMNI)
constexpr uint8_t WUD_BIT_TURN_RIGHT = 1 << 7;  // quẹo phải (chỉ hiện khi MECANUM/OMNI)
// v8: 4 nút D-pad (web: Cài đặt -> Tay điều khiển -> D-pad). Gửi ở byte 5 của gói CONTROL;
// trong thư viện đánh số tiếp sau 8 nút trên: bit 8..11 của Car.data().buttons.
constexpr uint16_t WUD_BIT_UP    = 1 << 8;
constexpr uint16_t WUD_BIT_DOWN  = 1 << 9;
constexpr uint16_t WUD_BIT_LEFT  = 1 << 10;
constexpr uint16_t WUD_BIT_RIGHT = 1 << 11;

constexpr uint8_t WUD_TELEMETRY_FAILSAFE    = 1 << 0;
constexpr uint8_t WUD_TELEMETRY_NO_PWM_PIN  = 1 << 1;  // trong code chưa khai báo chân PWM (EN)
constexpr uint8_t WUD_TELEMETRY_SPEED_PWM   = 1 << 2;  // xe hiểu byte speedPwm (v6)
constexpr uint8_t WUD_TELEMETRY_PWM_REPORT  = 1 << 3;  // byte 4..8 có PWM thật 4 bánh (v7, Car.reportPwm)
