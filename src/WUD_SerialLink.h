#pragma once
// Đóng khung gói lệnh qua cổng serial — dùng cho Bluetooth Classic (HC-05, JDY-33...).
// Đồng bộ với web/src/protocol/serialFrame.ts và docs/protocol.md (mục Bluetooth Classic).
//
// Frame: [0xA5] [type] [len] [payload × len] [ck],  ck = type ^ len ^ từng byte payload.
// Payload giữ nguyên định dạng các gói BLE (CONTROL, TELEMETRY, CONFIG, TEST).

#include <stdint.h>
#include <stddef.h>

constexpr uint8_t WUD_FRAME_START       = 0xA5;
constexpr uint8_t WUD_FRAME_MAX_PAYLOAD = 32;

constexpr uint8_t WUD_FRAME_CONTROL     = 0x01;  // app -> xe: CONTROL 4/5 byte
constexpr uint8_t WUD_FRAME_TELEMETRY   = 0x02;  // xe -> app: TELEMETRY 4 byte
constexpr uint8_t WUD_FRAME_CONFIG      = 0x03;  // app -> xe: ghi CONFIG; xe -> app: trả CONFIG
constexpr uint8_t WUD_FRAME_CONFIG_READ = 0x04;  // app -> xe: xin CONFIG (rỗng)
constexpr uint8_t WUD_FRAME_TEST        = 0x05;  // app -> xe: TEST 2 byte
constexpr uint8_t WUD_FRAME_HELLO       = 0x06;  // app -> xe: rỗng; xe -> app: [phiên bản, caps, tên...]

constexpr uint8_t WUD_HELLO_CAP_CONFIG = 1 << 0;
constexpr uint8_t WUD_HELLO_CAP_TEST   = 1 << 1;

// Nhận từng byte; trả true khi vừa ghép xong 1 frame hợp lệ (đọc type(), payload(), length()).
// Byte rác / sai checksum bị bỏ, tự bắt lại ở 0xA5 kế tiếp.
class WUD_FrameParser {
public:
  bool feed(uint8_t b) {
    switch (_state) {
      case 0:
        if (b == WUD_FRAME_START) _state = 1;
        return false;
      case 1:
        if (b < WUD_FRAME_CONTROL || b > WUD_FRAME_HELLO) {
          _state = (b == WUD_FRAME_START) ? 1 : 0;  // type lạ -> 0xA5 trước là rác
          return false;
        }
        _type = b;
        _ck = b;
        _state = 2;
        return false;
      case 2:
        if (b > WUD_FRAME_MAX_PAYLOAD) {
          _state = (b == WUD_FRAME_START) ? 1 : 0;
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
        _state = (b == WUD_FRAME_START && b != _ck) ? 1 : 0;
        return b == _ck;
    }
  }

  uint8_t type() const { return _type; }
  const uint8_t* payload() const { return _buf; }
  uint8_t length() const { return _len; }

private:
  uint8_t _state = 0, _type = 0, _len = 0, _pos = 0, _ck = 0;
  uint8_t _buf[WUD_FRAME_MAX_PAYLOAD];
};

// Ghi 1 frame ra bất kỳ đối tượng nào có write(uint8_t) (HardwareSerial, SoftwareSerial...).
template <typename Out>
void wudWriteFrame(Out& out, uint8_t type, const uint8_t* payload, uint8_t len) {
  uint8_t ck = type ^ len;
  out.write(WUD_FRAME_START);
  out.write(type);
  out.write(len);
  for (uint8_t i = 0; i < len; i++) {
    out.write(payload[i]);
    ck ^= payload[i];
  }
  out.write(ck);
}
