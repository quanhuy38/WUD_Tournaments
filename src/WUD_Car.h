#pragma once
#include <Arduino.h>
#if defined(ESP32)
#include <atomic>
#include <functional>
#endif
#include "WUD_Protocol.h"
#include "WUD_SerialLink.h"
#include "WUD_Data.h"

// Chân LED báo trạng thái, tự chọn (không phải tham số):
// LED_BUILTIN nếu board có định nghĩa (Arduino Uno/Nano = D13), ngược lại GPIO2 (ESP32 DevKit).
#if defined(LED_BUILTIN)
constexpr int STATUS_LED_PIN = LED_BUILTIN;
#else
constexpr int STATUS_LED_PIN = 2;
#endif

#if defined(ESP32)
class NimBLECharacteristic;
#endif

enum class StopReason : uint8_t { Boot, Timeout, Disconnect };

// Kết nối Bluetooth với web gamepad NQFT và NHẬN dữ liệu. Không điều khiển động cơ:
// đọc Car.data() rồi tự viết phần chạy xe.
// Chạy trên cả ESP32 (BLE nội bộ hoặc UART MKE-M15/HC-05) và Arduino AVR (Uno/Nano/Mega + MKE-M15/HC-05).
class RcCar {
public:
#if defined(ESP32)
  using Callback = std::function<void()>;
#else
  using Callback = void (*)();
#endif

  RcCar();

  // ===== 1. Kết nối =====

  // Đặt tên 4 ký tự ASCII bất kỳ, ví dụ "AA11" -> "RC-Car-AA11" (SPP: "RC-Car-AA11-SPP").
  // Gọi TRƯỚC begin() / beginSerial().
  // - Trên ESP32 BLE: đặt tên phát BLE.
  // - Khi dùng beginSerial(): tự gọi setMkeName() để đổi tên BLE & SPP của mạch MKE-M15 (JDY-33).
  // Sai độ dài -> trả false, giữ tên mặc định.
  bool setName(const char* code);
  const char* name() const { return _name; }

#if defined(ESP32)
  // Bật BLE (chỉ ESP32) và phát sóng. LED ở STATUS_LED_PIN tự chớp theo trạng thái:
  // nháy chậm = chờ kết nối, nháy nhanh = failsafe, sáng liên tục = đang nhận lệnh.
  // debugMode: 1 (mặc định) = in dữ liệu nhận được ([CMD], [BTN]) ra Serial; 0 = không in.
  bool begin(bool debugMode = true);

  // ESP32: dùng module Bluetooth UART (MKE-M15 / JDY-33, HC-05...) nối vào chân rxPin/txPin.
  //   port  : cổng UART nối module, thường Serial2 (Serial để in log qua USB)
  //   rxPin : chân ESP32 nhận  <- TX của module
  //   txPin : chân ESP32 gửi   -> RX của module
  //   baud  : baud của module, MKE-M15 / HC-05 mặc định 9600
  bool beginSerial(HardwareSerial& port, int rxPin, int txPin, uint32_t baud = 9600, bool debugMode = true);
#elif defined(ESP8266)
  // ESP8266 chỉ có Wi-Fi, không có BLE nội bộ -> hãy dùng beginSerial() với module Bluetooth UART.
  [[deprecated("ESP8266 khong co BLE noi bo; hay dung Car.beginSerial() voi module Bluetooth UART (MKE-M15 / HC-05)")]]
  bool begin(bool debugMode = true);
#endif

  // Dùng trên cả Arduino (Uno/Nano/Mega) và ESP32: mở cổng HardwareSerial (ví dụ Serial trên D0/D1,
  // hoặc Serial1/2/3 trên Mega) ở tốc độ `baud` (mặc định 9600).
  // Nếu `port` chính là Serial (D0/D1 trên Uno), thư viện tự tắt log nội bộ để không trộn chữ vào gói nhị phân.
  bool beginSerial(HardwareSerial& port, uint32_t baud = 9600, bool debugMode = false);

  // Dùng với bất kỳ cổng Stream nào đã gọi .begin() trước (ví dụ SoftwareSerial bt(2, 4)).
  bool beginSerial(Stream& port, bool debugMode = false);

  // Đổi tên phát BLE & SPP cho module MKE-M15 (JDY-33) đang nối qua beginSerial().
  // code = đúng 4 ký tự ASCII bất kỳ (ví dụ "AA11" -> BLE: "RC-Car-AA11", SPP: "RC-Car-AA11-SPP").
  // Gọi SAU beginSerial(), khi MKE-M15 chưa kết nối Bluetooth.
  bool setMkeName(const char* code);

  // Bật / tắt gửi ngược gói nhị phân HELLO & TELEMETRY qua UART (mặc định true).
  // Đặt false khi cắm MKE-M15 vào D0/D1 trên Arduino Uno mà vẫn muốn mở Serial Monitor xem chữ sạch.
  void setTelemetryEnabled(bool enabled) { _telemetryEnabled = enabled; }

  // ===== 2. Nhận dữ liệu =====

  // Gọi ở đầu mỗi vòng loop(): đọc dữ liệu mới, kiểm tra failsafe, gửi telemetry, chớp LED.
  // Không dùng delay() dài trong loop().
  void update();

  // Toàn bộ dữ liệu nhận được (xem WUD_Data.h).
  const CarData& data() const { return _data; }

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
  // Nơi in log. Mặc định Serial (tự tắt nếu beginSerial dùng chính Serial); nullptr = tắt log.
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
  void enterFailsafe(StopReason reason);
  void processConfig();
  void processTest(uint32_t now);
  void loadConfig();
  void saveConfig();
  void sendTelemetry();
  void updateLed(uint32_t now);
  uint16_t readBatteryMv();
  void logf(const char* fmt, ...);
#if defined(__AVR__)
  void logf_P(const char* fmtP, ...);
#endif
  void pollSerial(uint32_t now);
  void handleFrame(uint8_t type, const uint8_t* d, uint8_t len);

  CarData _data;

#if defined(ESP32)
  // Trạng thái dùng chung giữa task BLE và loop().
  std::atomic<uint32_t> _packet{0};
  std::atomic<uint32_t> _packetMs{0};
  std::atomic<uint32_t> _packetCount{0};
  std::atomic<bool> _hasPacket{false};
  std::atomic<uint8_t> _speedPwm{255};
  std::atomic<uint8_t> _dpad{0};
  std::atomic<bool> _connectedRaw{false};
  std::atomic<uint16_t> _testPacket{TEST_STOP};
  std::atomic<uint32_t> _testMs{0};
  std::atomic<bool> _hasTest{false};
#else
  uint32_t _packet = 0;
  uint32_t _packetMs = 0;
  uint32_t _packetCount = 0;
  bool _hasPacket = false;
  uint8_t _speedPwm = 255;
  uint8_t _dpad = 0;
  bool _connectedRaw = false;
  uint16_t _testPacket = TEST_STOP;
  uint32_t _testMs = 0;
  bool _hasTest = false;
#endif
  uint8_t _cfgPending[CONFIG_PACKET_LEN] = {0};
  size_t _cfgPendingLen = 0;
  bool _cfgHasPending = false;

  bool _begun = false;
  char _name[20] = {0};
  char _code[5] = {0};  // 4 ký tự người dùng đặt qua setName() (rỗng = chưa gọi)
  int _ledPin = -1;
  int _batPin = -1;
  float _batRatio = 1.0f;
  Print* _log;
  bool _debugMode = true;
  bool _telemetryEnabled = true;
  uint32_t _lastLogMs = 0;
  uint32_t _lastTelemetryMs = 0;
  int16_t _pwm[4] = {0, 0, 0, 0};
  bool _pwmReported = false;
  bool _pwmDirty = false;

  Stream* _serial = nullptr;  // != nullptr: chế độ UART (MKE-M15 / JDY-33 / HC-05)
  FrameParser _parser;
  uint32_t _lastRxMs = 0;

#if defined(ESP32)
  NimBLECharacteristic* _telemetryChar = nullptr;
  NimBLECharacteristic* _configChar = nullptr;
#endif

  Callback _onConnect = nullptr;
  Callback _onDisconnect = nullptr;
  Callback _onChange = nullptr;
  Callback _onConfigChange = nullptr;
};

extern RcCar Car;
