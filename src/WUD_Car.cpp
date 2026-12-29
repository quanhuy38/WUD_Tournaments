#include "WUD_Car.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(ESP32)
#include <NimBLEDevice.h>
#include <Preferences.h>

// Core esp32 4.x giải phóng bộ nhớ BLE lúc khởi động nếu không thư viện nào báo đang dùng BLE.
// NimBLE-Arduino 2.5.x chưa báo, nên thư viện này tự báo; thiếu dòng này NimBLEDevice::init() thất bại.
// Core 3.x không có header này và không giải phóng bộ nhớ BLE.
#if __has_include("esp32-hal-alloc-ble-mem.h")
#include "esp32-hal-alloc-ble-mem.h"
#endif
#elif defined(__AVR__)
#define WUD_USE_AVR_EEPROM 1
#include <avr/eeprom.h>
#include <avr/pgmspace.h>
#elif defined(ESP8266)
#define WUD_USE_ESP8266_EEPROM 1
#include <EEPROM.h>
#endif

// Trên AVR (RAM 2 KB): đặt chuỗi định dạng log trong Flash (PROGMEM) để tiết kiệm SRAM.
#if defined(__AVR__)
#define WUD_LOGF(fmt, ...) logf_P(PSTR(fmt), ##__VA_ARGS__)
#else
#define WUD_LOGF(...) logf(__VA_ARGS__)
#endif

RcCar Car;

namespace {

constexpr uint32_t FAILSAFE_TIMEOUT_MS    = 500;
constexpr uint32_t TEST_TIMEOUT_MS        = 300;   // web gửi gói TEST mỗi 100 ms khi giữ nút
constexpr uint32_t TELEMETRY_INTERVAL_MS  = 500;
constexpr uint32_t PWM_REPORT_MIN_MS      = 50;    // PWM đổi -> gửi telemetry sớm, nhưng không quá 20 lần/giây
constexpr uint32_t LOG_INTERVAL_MS        = 200;   // giới hạn tần suất log [CMD]
constexpr uint32_t LED_SLOW_MS            = 500;   // chờ kết nối
constexpr uint32_t LED_FAST_MS            = 100;   // failsafe
// Bluetooth UART không báo kết nối/ngắt như BLE nội bộ: coi là "đã kết nối" khi còn nhận frame.
constexpr uint32_t SERIAL_LINK_TIMEOUT_MS = 1500;

#if defined(ESP32)
// Thông số kết nối BLE (đơn vị 1.25 ms; timeout đơn vị 10 ms).
constexpr uint16_t CONN_MIN_INTERVAL = 6;    // 7.5 ms
constexpr uint16_t CONN_MAX_INTERVAL = 12;   // 15 ms
constexpr uint16_t CONN_LATENCY      = 0;
constexpr uint16_t CONN_TIMEOUT      = 200;  // 2 s

constexpr const char* PREFS_NS  = "wud";
constexpr const char* PREFS_KEY = "cfg";

portMUX_TYPE g_cfgMux = portMUX_INITIALIZER_UNLOCKED;
#elif defined(WUD_USE_AVR_EEPROM)
constexpr uintptr_t EEPROM_ADDR = 0;
constexpr uint8_t EEPROM_MAGIC  = 0x5A;
#elif defined(WUD_USE_ESP8266_EEPROM)
constexpr int EEPROM_ADDR       = 0;
constexpr uint8_t EEPROM_MAGIC  = 0x5A;
constexpr size_t EEPROM_SIZE    = 1 + CONFIG_PACKET_LEN;
bool g_eepromBegun = false;

void ensureEsp8266Eeprom() {
  if (!g_eepromBegun) {
    EEPROM.begin(EEPROM_SIZE);
    g_eepromBegun = true;
  }
}
#endif

const char* const WHEEL_NAMES[4] = {"FL", "FR", "BL", "BR"};
const char* const STOP_REASONS[3] = {"boot", "command timeout", "disconnected"};

int clamp100(int v) { return v > 100 ? 100 : (v < -100 ? -100 : v); }

// Ví dụ mask 0x30 -> "TRIANGLE+CROSS"; 0 -> "-".
const char* buttonList(uint16_t mask, char* buf, size_t len) {
  size_t n = 0;
  buf[0] = '\0';
  for (uint8_t i = 0; i < CarData::BUTTON_COUNT; i++) {
    if (!(mask & (1u << i))) continue;
    n += snprintf(buf + n, n < len ? len - n : 0, "%s%s", n ? "+" : "", CarData::buttonName(i));
  }
  return n ? buf : "-";
}

// 1 byte = dấu của 4 bánh, mỗi bánh 2 bit (FL = bit 0..1, ... BR = bit 6..7): 0 = 0, 1 = +1, 3 = -1.
uint8_t packSigns(const int8_t* m) {
  uint8_t b = 0;
  for (int i = 0; i < 4; i++) b |= (m[i] > 0 ? 1 : (m[i] < 0 ? 3 : 0)) << (2 * i);
  return b;
}

void unpackSigns(uint8_t b, int8_t* m) {
  for (int i = 0; i < 4; i++) {
    uint8_t code = (b >> (2 * i)) & 3;
    m[i] = code == 1 ? 1 : (code == 3 ? -1 : 0);
  }
}

void encodeConfig(const CarConfig& c, uint8_t* out) {
  out[0] = CONFIG_VERSION;
  for (int i = 0; i < 4; i++) out[1 + i] = c.trim[i];
  out[5] = c.minPwm;
  out[6] = c.invertMask;
  out[7] = c.turnSpeed;
  out[8] = c.customMatrix ? 1 : 0;
  for (int a = 0; a < 3; a++) out[9 + a] = packSigns(c.matrix[a]);
}

// Nhận cả v1 (8 byte, không có ma trận) và v2 (12 byte).
bool decodeConfig(const uint8_t* in, size_t len, CarConfig& c) {
  if (len < CONFIG_V1_LEN) return false;
  if (in[0] == 1) {
    c.customMatrix = false;
  } else if (in[0] == 2 && len >= CONFIG_PACKET_LEN) {
    c.customMatrix = in[8] & 1;
    for (int a = 0; a < 3; a++) unpackSigns(in[9 + a], c.matrix[a]);
  } else {
    return false;
  }
  for (int i = 0; i < 4; i++) c.trim[i] = in[1 + i] > 100 ? 100 : in[1 + i];
  c.minPwm = in[5];
  c.invertMask = in[6] & 0x0F;
  c.turnSpeed = in[7] > 100 ? 100 : in[7];
  return true;
}

#if defined(ESP32)
class ServerCallbacks : public NimBLEServerCallbacks {
public:
  explicit ServerCallbacks(RcCar* car) : _car(car) {}
  void onConnect(NimBLEServer* server, NimBLEConnInfo& info) override {
    _car->_bleConnected(true);
    server->updateConnParams(info.getConnHandle(), CONN_MIN_INTERVAL, CONN_MAX_INTERVAL,
                             CONN_LATENCY, CONN_TIMEOUT);
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
    _car->_bleConnected(false);
    NimBLEDevice::startAdvertising();
  }

private:
  RcCar* _car;
};

// Một lớp gọi lại cho cả 3 characteristic ghi (CONTROL, CONFIG, TEST).
class WriteCallbacks : public NimBLECharacteristicCallbacks {
public:
  using Handler = void (RcCar::*)(const uint8_t*, size_t);
  WriteCallbacks(RcCar* car, Handler h) : _car(car), _h(h) {}
  void onWrite(NimBLECharacteristic* chr, NimBLEConnInfo&) override {
    NimBLEAttValue v = chr->getValue();
    (_car->*_h)(v.data(), v.length());
  }

private:
  RcCar* _car;
  Handler _h;
};
#endif

}  // namespace

// ============================================================================

RcCar::RcCar() : _log(&Serial) {}

void RcCar::logf(const char* fmt, ...) {
  if (!_log) return;
#if defined(ESP32)
  char buf[192];
#else
  char buf[96];
#endif
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  _log->print(buf);
}

#if defined(__AVR__)
void RcCar::logf_P(const char* fmtP, ...) {
  if (!_log) return;
  char buf[96];
  va_list ap;
  va_start(ap, fmtP);
  vsnprintf_P(buf, sizeof(buf), fmtP, ap);
  va_end(ap);
  _log->print(buf);
}
#endif

// ----------------------------------------------------------------------------
// 1. Kết nối

bool RcCar::setName(const char* code) {
  if (_begun) {
    WUD_LOGF("[BT] setName() phai goi truoc begin()\n");
    return false;
  }
  if (!wud_detail::isValidCarCode(code)) {
    WUD_LOGF("[BT] Ten '%s' khong hop le: can dung 4 ky tu ASCII, vi du AA11\n", code ? code : "");
    return false;
  }
  memcpy(_code, code, 4);
  _code[4] = '\0';
  snprintf(_name, sizeof(_name), "%s%.4s", DEVICE_NAME_PREFIX, _code);
  return true;
}

// Phần chung của begin() và beginSerial(): LED, cấu hình trong flash/EEPROM, tên mặc định.
bool RcCar::beginCommon(bool debugMode) {
  _debugMode = debugMode;
  _ledPin = STATUS_LED_PIN;
  if (_ledPin >= 0) {
    pinMode(_ledPin, OUTPUT);
#if defined(ESP8266)
    digitalWrite(_ledPin, HIGH);  // LED_BUILTIN trên ESP8266 sáng ở mức LOW
#else
    digitalWrite(_ledPin, LOW);
#endif
  }
  loadConfig();
  enterFailsafe(StopReason::Boot);
  if (_name[0] == '\0') {
#if defined(ESP32)
    uint64_t mac = ESP.getEfuseMac();
    snprintf(_name, sizeof(_name), "%s%04X", DEVICE_NAME_PREFIX, (unsigned)((mac >> 32) & 0xFFFF));
#elif defined(ESP8266)
    snprintf(_name, sizeof(_name), "%s%04X", DEVICE_NAME_PREFIX, (unsigned)(ESP.getChipId() & 0xFFFF));
#else
    snprintf(_name, sizeof(_name), "%sUNO1", DEVICE_NAME_PREFIX);
#endif
  }
  return true;
}

bool RcCar::beginSerial(Stream& port, bool debugMode) {
  if (_begun) return true;
  // Nếu Bluetooth dùng chính cổng Serial (D0/D1 trên Arduino Uno), tắt log nội bộ để tránh trộn chữ vào frame.
  if (static_cast<Print*>(&port) == _log) _log = nullptr;
  if (!beginCommon(debugMode)) return false;
  _serial = &port;
  _data.classic = true;
  _begun = true;
  if (_code[0] != '\0') setMkeName(_code);
  WUD_LOGF("[BT] Che do Bluetooth UART, ten %s (protocol v%d). Cho ket noi...\n", _name, PROTOCOL_VERSION);
  return true;
}

bool RcCar::beginSerial(HardwareSerial& port, uint32_t baud, bool debugMode) {
  if (_begun) return true;
  port.begin(baud);
  return beginSerial(static_cast<Stream&>(port), debugMode);
}

#if defined(ESP32)
bool RcCar::beginSerial(HardwareSerial& port, int rxPin, int txPin, uint32_t baud, bool debugMode) {
  if (_begun) return true;
  port.begin(baud, SERIAL_8N1, rxPin, txPin);
  if (!beginSerial(static_cast<Stream&>(port), debugMode)) return false;
  WUD_LOGF("[BT] UART RX=%d TX=%d, %lu baud\n", rxPin, txPin, (unsigned long)baud);
  return true;
}
#endif

bool RcCar::setMkeName(const char* code) {
  if (!_serial) {
    WUD_LOGF("[BT] setMkeName() chi dung sau beginSerial()\n");
    return false;
  }
  if (!wud_detail::isValidCarCode(code)) {
    WUD_LOGF("[BT] Ten '%s' khong hop le: can dung 4 ky tu ASCII, vi du AA11\n", code ? code : "");
    return false;
  }
  memcpy(_code, code, 4);
  _code[4] = '\0';
  snprintf(_name, sizeof(_name), "%s%.4s", DEVICE_NAME_PREFIX, _code);
  bool ok = ::setMkeName(*_serial, _code);
  if (ok) {
    WUD_LOGF("[BT] Da dong bo ten MKE-M15: %s / %s-SPP\n", _name, _name);
  } else {
    WUD_LOGF("[BT] Khong vao duoc che do AT cua MKE-M15 (dang ket noi hoac sai day/baud)\n");
  }
  return ok;
}

#if defined(ESP32)
bool RcCar::begin(bool debugMode) {
  if (_begun) return true;
  if (!beginCommon(debugMode)) return false;

  if (!NimBLEDevice::init(_name)) {
    logf("[BLE] Khong khoi dong duoc BLE\n");
    return false;
  }

  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks(this));
  NimBLEService* service = server->createService(CAR_SERVICE_UUID);

  NimBLECharacteristic* control = service->createCharacteristic(
      CONTROL_CHAR_UUID, NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE);
  control->setCallbacks(new WriteCallbacks(this, &RcCar::_bleControl));

  _telemetryChar = service->createCharacteristic(
      TELEMETRY_CHAR_UUID, NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ);
  uint8_t zero[TELEMETRY_PACKET_LEN] = {0};
  _telemetryChar->setValue(zero, sizeof(zero));

  _configChar = service->createCharacteristic(
      CONFIG_CHAR_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE);
  _configChar->setCallbacks(new WriteCallbacks(this, &RcCar::_bleConfig));
  uint8_t cfg[CONFIG_PACKET_LEN];
  encodeConfig(_data.config, cfg);
  _configChar->setValue(cfg, sizeof(cfg));

  NimBLECharacteristic* test = service->createCharacteristic(
      TEST_CHAR_UUID, NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE);
  test->setCallbacks(new WriteCallbacks(this, &RcCar::_bleTest));
  // NimBLE 2.x tự bật service khi server chạy, không cần service->start().

  // UUID 128-bit (18 byte) + tên không vừa 31 byte của gói quảng bá
  // -> UUID ở advertising data, tên ở scan response.
  NimBLEAdvertisementData advData;
  advData.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  advData.addServiceUUID(NimBLEUUID(CAR_SERVICE_UUID));
  NimBLEAdvertisementData scanData;
  scanData.setName(_name);

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->setAdvertisementData(advData);
  adv->setScanResponseData(scanData);
  adv->start();

  _begun = true;
  logf("[BLE] Dang phat song: %s (protocol v%d). Cho ket noi...\n", _name, PROTOCOL_VERSION);
  return true;
}
#elif defined(ESP8266)
bool RcCar::begin(bool debugMode) {
  (void)debugMode;
  WUD_LOGF("[BLE] ESP8266 khong co BLE noi bo! Hay dung Car.beginSerial() voi module Bluetooth UART (MKE-M15 / HC-05)\n");
  return false;
}
#endif

// ----------------------------------------------------------------------------
// Nhận gói từ BLE task (ESP32) hoặc từ pollSerial (UART)

void RcCar::_bleConnected(bool on) {
  _hasPacket = false;
  _connectedRaw = on;
}

void RcCar::_bleControl(const uint8_t* d, size_t len) {
  if (len < CONTROL_PACKET_LEN) return;  // gói không hợp lệ
  // Byte 4 (v6): PWM của mức tốc độ. Web cũ gửi 4 byte -> 255. 0 coi như 255.
  _speedPwm = (len >= CONTROL_SPEED_LEN && d[4]) ? d[4] : 255;
  // Byte 5 (v8): 4 nút D-pad. Web cũ không gửi -> 0.
  _dpad = len >= CONTROL_FULL_LEN ? (d[5] & 0x0F) : 0;
  _packet = (uint32_t)d[0] | ((uint32_t)d[1] << 8) | ((uint32_t)d[2] << 16) | ((uint32_t)d[3] << 24);
  _packetMs = millis();
  _packetCount++;
  _hasPacket = true;
}

void RcCar::_bleConfig(const uint8_t* d, size_t len) {
  if (len < CONFIG_V1_LEN) return;
  if (len > CONFIG_PACKET_LEN) len = CONFIG_PACKET_LEN;
#if defined(ESP32)
  portENTER_CRITICAL(&g_cfgMux);
#endif
  memcpy(_cfgPending, d, len);
  _cfgPendingLen = len;
  _cfgHasPending = true;
#if defined(ESP32)
  portEXIT_CRITICAL(&g_cfgMux);
#endif
}

void RcCar::_bleTest(const uint8_t* d, size_t len) {
  if (len < TEST_PACKET_LEN) return;
  _testPacket = (uint16_t)d[0] | ((uint16_t)d[1] << 8);
  _testMs = millis();
  _hasTest = true;
}

// ----------------------------------------------------------------------------
// 2. Nhận dữ liệu

void RcCar::update() {
  uint32_t now = millis();
  _data.changed = false;
  _data.pressed = 0;
  _data.released = 0;
  _data.configChanged = false;
  if (_serial) pollSerial(now);

  bool conn = _connectedRaw;
  if (conn && !_data.connected) {
    _data.connected = true;
    if (_serial) WUD_LOGF("[BT] Da ket noi (Bluetooth UART): %s\n", _name);
    else WUD_LOGF("[BLE] Da ket noi: %s\n", _name);
    if (_onConnect) _onConnect();
  } else if (!conn && _data.connected) {
    _data.connected = false;
    enterFailsafe(StopReason::Disconnect);
    if (_serial) WUD_LOGF("[BT] Mat ket noi\n");
    else WUD_LOGF("[BLE] Mat ket noi. Dang phat song lai...\n");
    if (_onDisconnect) _onDisconnect();
  }

  processConfig();

  if (_data.connected && _hasPacket) {
    uint32_t lastMs = _packetMs;
    // lastMs có thể mới hơn `now` nếu gói đến ngay sau khi đọc millis()
    uint32_t elapsed = (int32_t)(now - lastMs) > 0 ? now - lastMs : 0;
    if (elapsed > FAILSAFE_TIMEOUT_MS) {
      if (!_data.failsafe) enterFailsafe(StopReason::Timeout);
    } else {
      if (_data.failsafe) {
        _data.failsafe = false;
        WUD_LOGF("[SAFE] Nhan lenh tro lai\n");
      }
      uint32_t p = _packet;
      _data.lastPacketMs = lastMs;
      _data.packets = _packetCount;
      uint8_t pwm = _speedPwm;
      if (pwm != _data.speedPwm && _debugMode) WUD_LOGF("[CMD] muc toc do: PWM %u\n", pwm);
      _data.speedPwm = pwm;
      uint8_t dpad = _dpad;
      uint16_t buttons = (uint16_t)((p >> 24) & 0xFF) | ((uint16_t)dpad << 8);  // D-pad = bit 8..11
      applyControl((uint8_t)(p & 0xFF), (int8_t)clamp100((int8_t)((p >> 16) & 0xFF)),
                   (int8_t)clamp100((int8_t)((p >> 8) & 0xFF)), buttons);
    }
  } else if (_data.connected && !_data.failsafe) {
    enterFailsafe(StopReason::Timeout);
  }

  processTest(now);

  uint32_t sinceTelemetry = now - _lastTelemetryMs;
  if (_data.connected && _telemetryEnabled &&
      (sinceTelemetry >= TELEMETRY_INTERVAL_MS || (_pwmDirty && sinceTelemetry >= PWM_REPORT_MIN_MS))) {
    _lastTelemetryMs = now;
    sendTelemetry();
  }
  updateLed(now);
}

// So với gói trước: chỉ báo thay đổi khi x, y hoặc nút khác đi (seq không tính).
void RcCar::applyControl(uint8_t seq, int8_t x, int8_t y, uint16_t flags) {
  uint16_t old = _data.buttons;
  bool changed = x != _data.x || y != _data.y || flags != old;
  _data.seq = seq;
  _data.x = x;
  _data.y = y;
  _data.buttons = flags;
  if (!changed) return;

  _data.pressed = flags & ~old;   // 0 -> 1
  _data.released = old & ~flags;  // 1 -> 0
  _data.changed = true;

  if (_debugMode && _log) {  // DebugMode = 0 -> không in dữ liệu nhận được
    char a[112], b[112];
    if (_data.pressed || _data.released) {
      WUD_LOGF("[BTN] nhan=%s tha=%s\n", buttonList(_data.pressed, a, sizeof a),
               buttonList(_data.released, b, sizeof b));
    }
    uint32_t now = millis();
    if (now - _lastLogMs >= LOG_INTERVAL_MS) {
      _lastLogMs = now;
      WUD_LOGF("[CMD] seq=%3u x=%4d y=%4d btn=%s\n", seq, x, y, buttonList(flags, a, sizeof a));
    }
  }
  if (_onChange) _onChange();
}

// Mất lệnh: thả mọi nút, x = y = 0. Code của bạn nên dừng động cơ khi data().failsafe = true.
void RcCar::enterFailsafe(StopReason reason) {
  _data.failsafe = true;
  bool changed = _data.x != 0 || _data.y != 0 || _data.buttons != 0;
  _data.released |= _data.buttons;
  _data.x = 0;
  _data.y = 0;
  _data.buttons = 0;
  WUD_LOGF("[SAFE] Mat lenh: %s\n", STOP_REASONS[(uint8_t)reason]);
  if (changed) {
    _data.changed = true;
    if (_onChange) _onChange();
  }
}

// Nút KIỂM TRA trên web: chỉ ghi vào data() (bánh nào, tốc độ bao nhiêu), không chạy động cơ.
// Hết gói TEST quá TEST_TIMEOUT_MS, nhận 0xFF hoặc mất kết nối -> testActive = false.
void RcCar::processTest(uint32_t now) {
  uint8_t wheel = TEST_STOP;
  int speed = 0;
  if (_data.connected && _hasTest) {
    uint32_t lastMs = _testMs;
    uint32_t elapsed = (int32_t)(now - lastMs) > 0 ? now - lastMs : 0;
    uint16_t p = _testPacket;
    if (elapsed <= TEST_TIMEOUT_MS) {
      wheel = p & 0xFF;
      speed = clamp100((int8_t)(p >> 8));
    }
  }
  if (wheel < 4) {
    if (!_data.testActive || wheel != _data.testWheel) {
      WUD_LOGF("[TEST] Web yeu cau chay thu banh %s, toc do %d\n", WHEEL_NAMES[wheel], speed);
    }
    _data.testActive = true;
    _data.testWheel = wheel;
    _data.testSpeed = (int8_t)speed;
  } else if (_data.testActive) {
    _data.testActive = false;
    _data.testWheel = TEST_STOP;
    _data.testSpeed = 0;
    _hasTest = false;
    WUD_LOGF("[TEST] Dung chay thu\n");
  }
}

// ----------------------------------------------------------------------------
// 3. Ô CONFIG

void RcCar::processConfig() {
  uint8_t raw[CONFIG_PACKET_LEN];
  size_t len = 0;
  bool has;
#if defined(ESP32)
  portENTER_CRITICAL(&g_cfgMux);
#endif
  has = _cfgHasPending;
  if (has) {
    memcpy(raw, _cfgPending, sizeof(raw));
    len = _cfgPendingLen;
  }
  _cfgHasPending = false;
#if defined(ESP32)
  portEXIT_CRITICAL(&g_cfgMux);
#endif
  if (!has) return;

  CarConfig c = _data.config;
  if (!decodeConfig(raw, len, c)) {
    WUD_LOGF("[CFG] Bo qua: phien ban cau hinh %u khong ho tro\n", raw[0]);
    return;
  }
  _data.config = c;
  _data.configChanged = true;
  saveConfig();
#if defined(ESP32)
  uint8_t out[CONFIG_PACKET_LEN];
  encodeConfig(_data.config, out);
  if (_configChar) _configChar->setValue(out, sizeof(out));
#endif
  WUD_LOGF("[CFG] trim FL=%u FR=%u BL=%u BR=%u minPwm=%u dao=0x%X xoay=%u ma tran=%s\n", c.trim[0], c.trim[1],
           c.trim[2], c.trim[3], c.minPwm, c.invertMask, c.turnSpeed, c.customMatrix ? "tuy chinh" : "mac dinh");
  if (_onConfigChange) _onConfigChange();
}

void RcCar::loadConfig() {
#if defined(ESP32)
  Preferences prefs;
  if (!prefs.begin(PREFS_NS, true)) return;  // chưa có gì trong flash
  uint8_t raw[CONFIG_PACKET_LEN];
  size_t n = prefs.getBytesLength(PREFS_KEY);  // 8 byte (v1, bản cũ) hoặc 12 byte (v2)
  if (n >= CONFIG_V1_LEN && n <= sizeof(raw) && prefs.getBytes(PREFS_KEY, raw, n) == n) {
    decodeConfig(raw, n, _data.config);
  }
  prefs.end();
#elif defined(WUD_USE_AVR_EEPROM)
  if (eeprom_read_byte((const uint8_t*)EEPROM_ADDR) != EEPROM_MAGIC) return;
  uint8_t raw[CONFIG_PACKET_LEN];
  for (uint8_t i = 0; i < CONFIG_PACKET_LEN; i++) {
    raw[i] = eeprom_read_byte((const uint8_t*)(EEPROM_ADDR + 1 + i));
  }
  decodeConfig(raw, CONFIG_PACKET_LEN, _data.config);
#elif defined(WUD_USE_ESP8266_EEPROM)
  ensureEsp8266Eeprom();
  if (EEPROM.read(EEPROM_ADDR) != EEPROM_MAGIC) return;
  uint8_t raw[CONFIG_PACKET_LEN];
  for (uint8_t i = 0; i < CONFIG_PACKET_LEN; i++) {
    raw[i] = EEPROM.read(EEPROM_ADDR + 1 + i);
  }
  decodeConfig(raw, CONFIG_PACKET_LEN, _data.config);
#endif
}

void RcCar::saveConfig() {
#if defined(ESP32)
  Preferences prefs;
  if (!prefs.begin(PREFS_NS, false)) return;
  uint8_t raw[CONFIG_PACKET_LEN];
  encodeConfig(_data.config, raw);
  prefs.putBytes(PREFS_KEY, raw, sizeof(raw));
  prefs.end();
#elif defined(WUD_USE_AVR_EEPROM)
  uint8_t raw[CONFIG_PACKET_LEN];
  encodeConfig(_data.config, raw);
  eeprom_update_byte((uint8_t*)EEPROM_ADDR, EEPROM_MAGIC);
  for (uint8_t i = 0; i < CONFIG_PACKET_LEN; i++) {
    eeprom_update_byte((uint8_t*)(EEPROM_ADDR + 1 + i), raw[i]);
  }
#elif defined(WUD_USE_ESP8266_EEPROM)
  ensureEsp8266Eeprom();
  uint8_t raw[CONFIG_PACKET_LEN];
  encodeConfig(_data.config, raw);
  EEPROM.write(EEPROM_ADDR, EEPROM_MAGIC);
  for (uint8_t i = 0; i < CONFIG_PACKET_LEN; i++) {
    EEPROM.write(EEPROM_ADDR + 1 + i, raw[i]);
  }
  EEPROM.commit();
#endif
}

// ----------------------------------------------------------------------------
// Telemetry, LED, pin

uint16_t RcCar::readBatteryMv() {
  if (_batPin < 0) return 0;
#if defined(ESP32)
  return (uint16_t)(analogReadMilliVolts(_batPin) * _batRatio);
#elif defined(ESP8266)
  // NodeMCU / Wemos: chân A0 đo dải 0..3.3V (ESP8266EX trần là 0..1.0V -> chỉnh _batRatio tương ứng)
  return (uint16_t)(analogRead(_batPin) * (3300.0f / 1023.0f) * _batRatio);
#else
  return (uint16_t)(analogRead(_batPin) * (5000.0f / 1023.0f) * _batRatio);
#endif
}

void RcCar::reportPwm(int fl, int fr, int bl, int br) {
  const int v[4] = {fl, fr, bl, br};
  for (int i = 0; i < 4; i++) {
    int16_t c = (int16_t)(v[i] > 255 ? 255 : (v[i] < -255 ? -255 : v[i]));
    if (c != _pwm[i] || !_pwmReported) _pwmDirty = true;
    _pwm[i] = c;
  }
  _pwmReported = true;
}

void RcCar::sendTelemetry() {
#if defined(ESP32)
  if (!_telemetryChar && !_serial) return;
#else
  if (!_serial) return;
#endif
  uint16_t mv = readBatteryMv();
  uint8_t buf[TELEMETRY_PWM_LEN] = {
      (uint8_t)(mv & 0xFF),
      (uint8_t)(mv >> 8),
      (uint8_t)((_data.failsafe ? TELEMETRY_FAILSAFE : 0) | TELEMETRY_SPEED_PWM |
                (_pwmReported ? TELEMETRY_PWM_REPORT : 0)),
      _data.seq,
  };
  uint8_t len = TELEMETRY_PACKET_LEN;
  if (_pwmReported) {  // v7: |PWM| từng bánh + byte chiều
    uint8_t dir = 0;
    for (int i = 0; i < 4; i++) {
      buf[4 + i] = (uint8_t)abs(_pwm[i]);
      if (_pwm[i] < 0) dir |= 1 << i;
    }
    buf[8] = dir;
    len = TELEMETRY_PWM_LEN;
  }
  _pwmDirty = false;
  if (_serial) {
    writeFrame(*_serial, FRAME_TELEMETRY, buf, len);
    return;
  }
#if defined(ESP32)
  _telemetryChar->setValue(buf, len);
  _telemetryChar->notify();
#endif
}

void RcCar::updateLed(uint32_t now) {
  if (_ledPin < 0) return;
  bool on;
  if (!_data.connected) on = (now / LED_SLOW_MS) % 2;      // chờ kết nối
  else if (_data.failsafe) on = (now / LED_FAST_MS) % 2;   // đã kết nối nhưng chưa có lệnh
  else on = true;                                          // đang nhận lệnh
#if defined(ESP8266)
  digitalWrite(_ledPin, on ? LOW : HIGH);  // LED_BUILTIN trên ESP8266 sáng ở mức LOW
#else
  digitalWrite(_ledPin, on ? HIGH : LOW);
#endif
}

// ----------------------------------------------------------------------------
// Bluetooth UART (beginSerial): đọc frame từ UART, đưa vào cùng đường xử lý với BLE.

void RcCar::pollSerial(uint32_t now) {
  // Giới hạn mỗi vòng để loop() không bị kẹt nếu có nhiều byte rác.
  for (int n = 0; n < 128 && _serial->available() > 0; n++) {
    if (_parser.feed((uint8_t)_serial->read())) {
      _lastRxMs = now;
      _connectedRaw = true;
      handleFrame(_parser.type(), _parser.payload(), _parser.length());
    }
  }
  if (_connectedRaw && now - _lastRxMs > SERIAL_LINK_TIMEOUT_MS) _connectedRaw = false;
}

void RcCar::handleFrame(uint8_t type, const uint8_t* d, uint8_t len) {
  switch (type) {
    case FRAME_CONTROL:
      _bleControl(d, len);
      break;
    case FRAME_CONFIG:
      _bleConfig(d, len);
      processConfig();  // áp dụng ngay để lần CONFIG_READ ngay sau trả giá trị mới
      break;
    case FRAME_CONFIG_READ: {
      if (!_telemetryEnabled) break;
      uint8_t out[CONFIG_PACKET_LEN];
      encodeConfig(_data.config, out);
      writeFrame(*_serial, FRAME_CONFIG, out, sizeof(out));
      break;
    }
    case FRAME_TEST:
      _bleTest(d, len);
      break;
    case FRAME_HELLO: {
      if (!_telemetryEnabled) break;
      uint8_t out[2 + sizeof(_name)];
      out[0] = PROTOCOL_VERSION;
      out[1] = HELLO_CAP_CONFIG | HELLO_CAP_TEST;
      size_t n = strlen(_name);
      if (n > 14) n = 14;
      memcpy(out + 2, _name, n);
      writeFrame(*_serial, FRAME_HELLO, out, (uint8_t)(2 + n));
      break;
    }
  }
}
