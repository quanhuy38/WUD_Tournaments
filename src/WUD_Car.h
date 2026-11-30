#pragma once
#include <Arduino.h>
#include <atomic>
#include <functional>
#include "WUD_Protocol.h"
#include "WUD_SerialLink.h"
#include "WUD_Data.h"

// Chân LED báo trạng thái, tự chọn (không phải tham số):
// LED_BUILTIN nếu board có định nghĩa, ngược lại GPIO2 (LED trên đa số ESP32 DevKit).
#if defined(LED_BUILTIN)
#define WUD_LED_PIN LED_BUILTIN
#else
#define WUD_LED_PIN 2
#endif

class NimBLECharacteristic;

enum class WUD_StopReason : uint8_t { Boot, Timeout, Disconnect };

// Kết nối Bluetooth với web gamepad NQFT và NHẬN dữ liệu. Không điều khiển động cơ:
// đọc Car.data() rồi tự viết phần chạy xe.
class WUD_Car {
public:
  using Callback = std::function<void()>;

  WUD_Car();

  // ===== 1. Kết nối =====

  // code = 2 chữ cái + 2 chữ số, ví dụ "AA11" -> "RC-Car-AA11". Gọi trước begin().
  // Sai định dạng -> trả false, giữ tên mặc định (4 ký tự hex từ MAC).
  bool setName(const char* code);
  const char* name() const { return _name; }

  // Bật BLE (ESP32) và phát sóng. LED ở WUD_LED_PIN tự chớp theo trạng thái:
  // nháy chậm = chờ kết nối, nháy nhanh = failsafe, sáng liên tục = đang nhận lệnh.
  // debugMode: 1 (mặc định) = in dữ liệu nhận được ([CMD], [BTN]) ra Serial; 0 = không in.
  bool begin(bool debugMode = true);

  // Thay cho begin(): dùng module Bluetooth Classic (HC-05, HC-06, JDY-33...) nối vào UART,
  // KHÔNG bật BLE. Trên web chọn Cài đặt -> Kiểu kết nối -> Bluetooth Classic.
  //   port  : cổng UART nối module, thường Serial2 (Serial để in log qua USB)
  //   rxPin : chân ESP32 nhận  <- TX của module
  //   txPin : chân ESP32 gửi   -> RX của module
  //   baud  : baud của module, HC-05 / JDY-33 mặc định 9600
  bool beginSerial(HardwareSerial& port, int rxPin, int txPin, uint32_t baud = 9600, bool debugMode = true);

  // ===== 2. Nhận dữ liệu =====

  // Gọi ở đầu mỗi vòng loop(): đọc dữ liệu mới, kiểm tra failsafe, gửi telemetry, chớp LED.
  // Không dùng delay() dài trong loop().
  void update();

  // Toàn bộ dữ liệu nhận được (xem WUD_Data.h).
  const WUD_Data& data() const { return _data; }

  // Gọi lại khi: vừa kết nối / vừa mất kết nối / x, y hoặc nút đổi / nhận CONFIG mới.
  void onConnect(Callback cb) { _onConnect = cb; }
  void onDisconnect(Callback cb) { _onDisconnect = cb; }
  void onChange(Callback cb) { _onChange = cb; }
  void onConfigChange(Callback cb) { _onConfigChange = cb; }

  // ===== 3. Báo PWM thật lên web =====

  // Gọi mỗi khi code của bạn đặt PWM cho động cơ: web hiện 4 số này ở ô FL / FR / RL / RR.
  // Mỗi giá trị -255..255: dương = bánh quay chiều tiến, âm = lùi, 0 = đứng. Thứ tự FL, FR, BL, BR.
  // Ví dụ: analogWrite(EN_FL, 200); ... Car.reportPwm(200, 200, 200, 200);
  // Chưa gọi lần nào -> web hiện "—". Giá trị đổi thì gửi ngay (tối đa 20 lần/giây).
  void reportPwm(int fl, int fr, int bl, int br);

  // ===== Khác =====
  // Đo pin qua cầu phân áp để báo lên web. ratio = (R1 + R2) / R2.
  void setBatteryPin(int pin, float ratio) { _batPin = pin; _batRatio = ratio; }
  // Nơi in log. Mặc định Serial; nullptr = tắt log.
  void setLog(Print* out) { _log = out; }
  bool debugMode() const { return _debugMode; }

  // ----- Nội bộ: gọi từ task BLE (hoặc update() ở chế độ serial), người dùng không gọi -----
  void _bleConnected(bool on);
  void _bleControl(const uint8_t* data, size_t len);
  void _bleConfig(const uint8_t* data, size_t len);
  void _bleTest(const uint8_t* data, size_t len);

private:
  bool beginCommon(bool debugMode);
  void applyControl(uint8_t seq, int8_t x, int8_t y, uint16_t buttons);
  void enterFailsafe(WUD_StopReason reason);
  void processConfig();
  void processTest(uint32_t now);
  void loadConfig();
  void saveConfig();
  void sendTelemetry();
  void updateLed(uint32_t now);
  uint16_t readBatteryMv();
  void logf(const char* fmt, ...);
  void pollSerial(uint32_t now);
  void handleFrame(uint8_t type, const uint8_t* d, uint8_t len);

  WUD_Data _data;

  // Trạng thái dùng chung giữa task BLE và loop().
  std::atomic<uint32_t> _packet{0};
  std::atomic<uint32_t> _packetMs{0};
  std::atomic<uint32_t> _packetCount{0};
  std::atomic<bool> _hasPacket{false};
  std::atomic<uint8_t> _speedPwm{255};
  std::atomic<uint8_t> _dpad{0};  // v8: byte 5 của CONTROL
  std::atomic<bool> _connectedRaw{false};
  uint8_t _cfgPending[WUD_CONFIG_PACKET_LEN] = {0};
  size_t _cfgPendingLen = 0;
  bool _cfgHasPending = false;
  std::atomic<uint16_t> _testPacket{WUD_TEST_STOP};  // byte thấp = bánh, byte cao = tốc độ
  std::atomic<uint32_t> _testMs{0};
  std::atomic<bool> _hasTest{false};

  bool _begun = false;
  char _name[20] = {0};
  int _ledPin = -1;
  int _batPin = -1;
  float _batRatio = 1.0f;
  Print* _log;
  bool _debugMode = true;
  uint32_t _lastLogMs = 0;
  uint32_t _lastTelemetryMs = 0;
  int16_t _pwm[4] = {0, 0, 0, 0};
  bool _pwmReported = false;
  bool _pwmDirty = false;

  HardwareSerial* _serial = nullptr;  // != nullptr: chế độ Bluetooth Classic (beginSerial)
  WUD_FrameParser _parser;
  uint32_t _lastRxMs = 0;

  NimBLECharacteristic* _telemetryChar = nullptr;
  NimBLECharacteristic* _configChar = nullptr;

  Callback _onConnect, _onDisconnect, _onChange, _onConfigChange;
};

extern WUD_Car Car;
