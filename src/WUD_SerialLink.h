#pragma once
// Đóng khung gói lệnh qua cổng serial — dùng cho Bluetooth UART (MKE-M15 / JDY-33, HC-05, HC-06...).
// Đồng bộ với web/src/protocol/serialFrame.ts và docs/protocol.md (mục BLE UART & Bluetooth Classic).
//
// Frame: [0xA5] [type] [len] [payload × len] [ck],  ck = type ^ len ^ từng byte payload.
// Payload giữ nguyên định dạng các gói BLE (CONTROL, TELEMETRY, CONFIG, TEST).

#include <stdint.h>
#include <stddef.h>

constexpr uint8_t FRAME_START       = 0xA5;
constexpr uint8_t FRAME_MAX_PAYLOAD = 32;

constexpr uint8_t FRAME_CONTROL     = 0x01;  // app -> xe: CONTROL 4/5/6 byte
constexpr uint8_t FRAME_TELEMETRY   = 0x02;  // xe -> app: TELEMETRY 4/9 byte
constexpr uint8_t FRAME_CONFIG      = 0x03;  // app -> xe: ghi CONFIG; xe -> app: trả CONFIG
constexpr uint8_t FRAME_CONFIG_READ = 0x04;  // app -> xe: xin CONFIG (rỗng)
constexpr uint8_t FRAME_TEST        = 0x05;  // app -> xe: TEST 2 byte
constexpr uint8_t FRAME_HELLO       = 0x06;  // app -> xe: rỗng; xe -> app: [phiên bản, caps, tên...]

constexpr uint8_t HELLO_CAP_CONFIG = 1 << 0;
constexpr uint8_t HELLO_CAP_TEST   = 1 << 1;

// Nhận từng byte; trả true khi vừa ghép xong 1 frame hợp lệ (đọc type(), payload(), length()).
// Byte rác / sai checksum bị bỏ, tự bắt lại ở 0xA5 kế tiếp.
class FrameParser {
public:
  bool feed(uint8_t b) {
    switch (_state) {
      case 0:
        if (b == FRAME_START) _state = 1;
        return false;
      case 1:
        if (b < FRAME_CONTROL || b > FRAME_HELLO) {
          _state = (b == FRAME_START) ? 1 : 0;  // type lạ -> 0xA5 trước là rác
          return false;
        }
        _type = b;
        _ck = b;
        _state = 2;
        return false;
      case 2:
        if (b > FRAME_MAX_PAYLOAD) {
          _state = (b == FRAME_START) ? 1 : 0;
          return false;
        }
        _len = b;
        _ck ^= b;
        _pos = 0;
        _state = _len ? 3 : 4;
        return false;
      case 3:
        _buf[_pos++] = b;
        _ck ^= b;
        if (_pos >= _len) _state = 4;
        return false;
      default:  // 4: checksum
        _state = (b == FRAME_START && b != _ck) ? 1 : 0;
        return b == _ck;
    }
  }

  uint8_t type() const { return _type; }
  const uint8_t* payload() const { return _buf; }
  uint8_t length() const { return _len; }

private:
  uint8_t _state = 0, _type = 0, _len = 0, _pos = 0, _ck = 0;
  uint8_t _buf[FRAME_MAX_PAYLOAD];
};

// Ghi 1 frame ra bất kỳ đối tượng nào có write(uint8_t) (HardwareSerial, SoftwareSerial...).
template <typename Out>
void writeFrame(Out& out, uint8_t type, const uint8_t* payload, uint8_t len) {
  uint8_t ck = type ^ len;
  out.write(FRAME_START);
  out.write(type);
  out.write(len);
  for (uint8_t i = 0; i < len; i++) {
    out.write(payload[i]);
    ck ^= payload[i];
  }
  out.write(ck);
}

#if defined(ARDUINO)
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace wud_detail {

inline size_t sendAt(Stream& port, const char* cmd, char* resp, size_t respSize, unsigned long timeoutMs = 250) {
  while (port.available()) port.read();
  port.print(cmd);
  port.print(F("\r\n"));
#if !defined(ESP8266)
  port.flush();
#endif
  size_t n = 0;
  unsigned long t0 = millis();
  unsigned long lastByte = t0;
  while (millis() - t0 < timeoutMs) {
    while (port.available()) {
      char c = (char)port.read();
      if (resp && n + 1 < respSize) resp[n++] = c;
      lastByte = millis();
    }
    if (resp && n > 0 && resp[n - 1] == '\n' && millis() - lastByte >= 30) break;
#if defined(ESP8266)
    yield();
#endif
  }
  if (resp && respSize > 0) resp[n] = '\0';
  return n;
}

inline bool extractAtValue(const char* resp, char* out, size_t outSize) {
  const char* eq = strchr(resp, '=');
  if (!eq) return false;
  eq++;
  size_t i = 0;
  while (*eq && *eq != '\r' && *eq != '\n' && i + 1 < outSize) out[i++] = *eq++;
  out[i] = '\0';
  return true;
}

inline bool isValidCarCode(const char* code) {
  if (!code || strlen(code) != 4) return false;
  for (int i = 0; i < 4; i++) {
    uint8_t ch = (uint8_t)code[i];
    if (ch < 0x20 || ch > 0x7E) return false;
  }
  return true;
}

}  // namespace wud_detail

// Đổi tên phát Bluetooth BLE & SPP cho module MKE-M15 (JDY-33) bằng lệnh AT.
// Quy tắc: `code` phải đúng 4 ký tự ASCII in được (ví dụ "UNO1" hoặc "AA11"):
//   - BLE: "RC-Car-<code"     (ví dụ "RC-Car-UNO1")
//   - SPP: "RC-Car-<code>-SPP" (ví dụ "RC-Car-UNO1-SPP")
// Gọi trong setup() sau port.begin(9600), khi MKE-M15 CHƯA kết nối Bluetooth.
// Tự kiểm tra tên hiện tại: khớp rồi thì bỏ qua, khác mới ghi + AT+RESET (tránh ghi flash lặp lại).
// Trả về true nếu mạch MKE-M15 phản hồi OK (đã đúng tên hoặc vừa đổi xong), false nếu sai code / không vào được AT.
inline bool setMkeName(Stream& port, const char* code) {
  if (!wud_detail::isValidCarCode(code)) return false;

  char bleName[16], sppName[20];
  snprintf(bleName, sizeof(bleName), "RC-Car-%.4s", code);
  snprintf(sppName, sizeof(sppName), "RC-Car-%.4s-SPP", code);

#if defined(ESP8266)
  // ESP8266 boot nhanh (~100 ms, nhanh hơn Uno Optiboot ~1,5 s) và ROM bootloader phun log
  // 74880 baud ra TX (GPIO1) làm bẩn bộ đệm AT của MKE-M15 -> chờ lâu hơn, xả bộ đệm và thử lại AT.
  delay(600);
  char resp[48], cur[24], cmd[28];
  bool atReady = false;
  for (uint8_t attempt = 0; attempt < 6; attempt++) {
    if (attempt == 0) {
      port.print(F("\r\n"));
      delay(80);
    }
    if (wud_detail::sendAt(port, "AT", resp, sizeof(resp), 300) > 0 && strstr(resp, "OK")) {
      atReady = true;
      break;
    }
    delay(150);
  }
  if (!atReady) return false;
#else
  delay(350);  // đợi MKE-M15 khởi động xong
  char resp[48], cur[24], cmd[28];
  if (wud_detail::sendAt(port, "AT", resp, sizeof(resp), 200) == 0 || !strstr(resp, "OK")) return false;
#endif

  bool changed = false;
  wud_detail::sendAt(port, "AT+NAMB", resp, sizeof(resp), 250);
  if (!wud_detail::extractAtValue(resp, cur, sizeof(cur)) || strcmp(cur, bleName) != 0) {
    snprintf(cmd, sizeof(cmd), "AT+NAMB%s", bleName);
    wud_detail::sendAt(port, cmd, resp, sizeof(resp), 250);
    changed = true;
  }

  wud_detail::sendAt(port, "AT+NAME", resp, sizeof(resp), 250);
  if (!wud_detail::extractAtValue(resp, cur, sizeof(cur)) || strcmp(cur, sppName) != 0) {
    snprintf(cmd, sizeof(cmd), "AT+NAME%s", sppName);
    wud_detail::sendAt(port, cmd, resp, sizeof(resp), 250);
    changed = true;
  }

  if (changed) {
    wud_detail::sendAt(port, "AT+RESET", resp, sizeof(resp), 200);
    delay(500);
    while (port.available()) port.read();
  }
  return true;
}
#endif
