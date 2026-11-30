#include "WUD_Car.h"
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <stdarg.h>

// Core esp32 4.x giải phóng bộ nhớ BLE lúc khởi động nếu không thư viện nào báo đang dùng BLE.
// NimBLE-Arduino 2.5.x chưa báo, nên thư viện này tự báo; thiếu dòng này NimBLEDevice::init() thất bại.
// Core 3.x không có header này và không giải phóng bộ nhớ BLE.
#if __has_include("esp32-hal-alloc-ble-mem.h")
#include "esp32-hal-alloc-ble-mem.h"
#endif

WUD_Car Car;

namespace {

constexpr uint32_t FAILSAFE_TIMEOUT_MS    = 500;
constexpr uint32_t TEST_TIMEOUT_MS        = 300;   // web gửi gói TEST mỗi 100 ms khi giữ nút
constexpr uint32_t TELEMETRY_INTERVAL_MS  = 500;
constexpr uint32_t PWM_REPORT_MIN_MS      = 50;    // PWM đổi -> gửi telemetry sớm, nhưng không quá 20 lần/giây
constexpr uint32_t LOG_INTERVAL_MS        = 200;   // giới hạn tần suất log [CMD]
constexpr uint32_t LED_SLOW_MS            = 500;   // chờ kết nối
constexpr uint32_t LED_FAST_MS            = 100;   // failsafe
// Bluetooth Classic không báo kết nối/ngắt như BLE: coi là "đã kết nối" khi còn nhận frame.
constexpr uint32_t SERIAL_LINK_TIMEOUT_MS = 1500;

// Thông số kết nối (đơn vị 1.25 ms; timeout đơn vị 10 ms).
constexpr uint16_t CONN_MIN_INTERVAL = 6;    // 7.5 ms
constexpr uint16_t CONN_MAX_INTERVAL = 12;   // 15 ms
constexpr uint16_t CONN_LATENCY      = 0;
constexpr uint16_t CONN_TIMEOUT      = 200;  // 2 s

constexpr const char* PREFS_NS  = "wud";
constexpr const char* PREFS_KEY = "cfg";

const char* const WHEEL_NAMES[4] = {"FL", "FR", "BL", "BR"};
const char* const STOP_REASONS[3] = {"boot", "command timeout", "disconnected"};

portMUX_TYPE g_cfgMux = portMUX_INITIALIZER_UNLOCKED;

int clamp100(int v) { return v > 100 ? 100 : (v < -100 ? -100 : v); }

// Ví dụ mask 0x30 -> "TRIANGLE+CROSS"; 0 -> "-".
const char* buttonList(uint16_t mask, char* buf, size_t len) {
  size_t n = 0;
  buf[0] = '\0';
  for (uint8_t i = 0; i < WUD_Data::BUTTON_COUNT; i++) {
    if (!(mask & (1u << i))) continue;
    n += snprintf(buf + n, n < len ? len - n : 0, "%s%s", n ? "+" : "", WUD_Data::buttonName(i));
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

void encodeConfig(const WUD_Config& c, uint8_t* out) {
  out[0] = WUD_CONFIG_VERSION;
  for (int i = 0; i < 4; i++) out[1 + i] = c.trim[i];
  out[5] = c.minPwm;
  out[6] = c.invertMask;
  out[7] = c.turnSpeed;
  out[8] = c.customMatrix ? 1 : 0;
  for (int a = 0; a < 3; a++) out[9 + a] = packSigns(c.matrix[a]);
}

// Nhận cả v1 (8 byte, không có ma trận) và v2 (12 byte).
bool decodeConfig(const uint8_t* in, size_t len, WUD_Config& c) {
  if (len < WUD_CONFIG_V1_LEN) return false;
  if (in[0] == 1) {
    c.customMatrix = false;
  } else if (in[0] == 2 && len >= WUD_CONFIG_PACKET_LEN) {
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

class ServerCallbacks : public NimBLEServerCallbacks {
public:
  explicit ServerCallbacks(WUD_Car* car) : _car(car) {}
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
  WUD_Car* _car;
};

// Một lớp gọi lại cho cả 3 characteristic ghi (CONTROL, CONFIG, TEST).
class WriteCallbacks : public NimBLECharacteristicCallbacks {
public:
  using Handler = void (WUD_Car::*)(const uint8_t*, size_t);
  WriteCallbacks(WUD_Car* car, Handler h) : _car(car), _h(h) {}
  void onWrite(NimBLECharacteristic* chr, NimBLEConnInfo&) override {
    NimBLEAttValue v = chr->getValue();
    (_car->*_h)(v.data(), v.length());
  }

private:
  WUD_Car* _car;
  Handler _h;
};

}  // namespace

// ============================================================================

WUD_Car::WUD_Car() : _log(&Serial) {}

void WUD_Car::logf(const char* fmt, ...) {
  if (!_log) return;
  char buf[192];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  _log->print(buf);
}

// ----------------------------------------------------------------------------
// 1. Kết nối

bool WUD_Car::setName(const char* code) {
  if (_begun) {
    logf("[BT] setName() phai goi truoc begin()\n");
    return false;
  }
  if (!code || strlen(code) != 4) {
    logf("[BT] Ten '%s' khong hop le: can 2 chu + 2 so, vi du AA11\n", code ? code : "");
    return false;
  }
  char c[4];
  for (int i = 0; i < 4; i++) c[i] = code[i];
  for (int i = 0; i < 2; i++) {
    if (c[i] >= 'a' && c[i] <= 'z') c[i] -= 'a' - 'A';
    if (c[i] < 'A' || c[i] > 'Z') {
      logf("[BT] Ten '%s' khong hop le: 2 ky tu dau phai la chu A-Z\n", code);
      return false;
    }
  }
  for (int i = 2; i < 4; i++) {
    if (c[i] < '0' || c[i] > '9') {
      logf("[BT] Ten '%s' khong hop le: 2 ky tu cuoi phai la so 0-9\n", code);
      return false;
    }
  }
  snprintf(_name, sizeof(_name), "%s%c%c%c%c", WUD_DEVICE_NAME_PREFIX, c[0], c[1], c[2], c[3]);
  return true;
}

// Phần chung của begin() và beginSerial(): LED, cấu hình trong flash, tên.
bool WUD_Car::beginCommon(bool debugMode) {
  _debugMode = debugMode;
  _ledPin = WUD_LED_PIN;
  if (_ledPin >= 0) {
    pinMode(_ledPin, OUTPUT);
    digitalWrite(_ledPin, LOW);
  }
  loadConfig();
  enterFailsafe(WUD_StopReason::Boot);
  if (_name[0] == '\0') {
    uint64_t mac = ESP.getEfuseMac();
    snprintf(_name, sizeof(_name), "%s%04X", WUD_DEVICE_NAME_PREFIX, (unsigned)((mac >> 32) & 0xFFFF));
  }
  return true;
}

bool WUD_Car::beginSerial(HardwareSerial& port, int rxPin, int txPin, uint32_t baud, bool debugMode) {
  if (_begun) return true;
  if (!beginCommon(debugMode)) return false;
  port.begin(baud, SERIAL_8N1, rxPin, txPin);
  _serial = &port;
  _data.classic = true;
  _begun = true;
  logf("[BT] Che do Bluetooth Classic (UART RX=%d TX=%d, %lu baud), ten %s (protocol v%d). Cho ket noi...\n",
       rxPin, txPin, (unsigned long)baud, _name, WUD_PROTOCOL_VERSION);
  return true;
}

bool WUD_Car::begin(bool debugMode) {
  if (_begun) return true;
  if (!beginCommon(debugMode)) return false;

  if (!NimBLEDevice::init(_name)) {
    logf("[BLE] Khong khoi dong duoc BLE\n");
    return false;
  }

  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks(this));
  NimBLEService* service = server->createService(WUD_SERVICE_UUID);

  NimBLECharacteristic* control = service->createCharacteristic(
      WUD_CONTROL_CHAR_UUID, NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE);
  control->setCallbacks(new WriteCallbacks(this, &WUD_Car::_bleControl));

  _telemetryChar = service->createCharacteristic(
      WUD_TELEMETRY_CHAR_UUID, NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ);
  uint8_t zero[WUD_TELEMETRY_PACKET_LEN] = {0};
  _telemetryChar->setValue(zero, sizeof(zero));

  _configChar = service->createCharacteristic(
      WUD_CONFIG_CHAR_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE);
  _configChar->setCallbacks(new WriteCallbacks(this, &WUD_Car::_bleConfig));
  uint8_t cfg[WUD_CONFIG_PACKET_LEN];
  encodeConfig(_data.config, cfg);
  _configChar->setValue(cfg, sizeof(cfg));

  NimBLECharacteristic* test = service->createCharacteristic(
      WUD_TEST_CHAR_UUID, NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE);
  test->setCallbacks(new WriteCallbacks(this, &WUD_Car::_bleTest));
  // NimBLE 2.x tự bật service khi server chạy, không cần service->start().

  // UUID 128-bit (18 byte) + tên không vừa 31 byte của gói quảng bá
  // -> UUID ở advertising data, tên ở scan response.
  NimBLEAdvertisementData advData;
  advData.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  advData.addServiceUUID(NimBLEUUID(WUD_SERVICE_UUID));
  NimBLEAdvertisementData scanData;
  scanData.setName(_name);

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->setAdvertisementData(advData);
  adv->setScanResponseData(scanData);
  adv->start();

  _begun = true;
  logf("[BLE] Dang phat song: %s (protocol v%d). Cho ket noi...\n", _name, WUD_PROTOCOL_VERSION);
  return true;
}

// ----------------------------------------------------------------------------
// Task BLE (chỉ ghi biến atomic / vùng đệm có khoá, không xử lý gì thêm)

void WUD_Car::_bleConnected(bool on) {
  _hasPacket = false;
  _connectedRaw = on;
}

void WUD_Car::_bleControl(const uint8_t* d, size_t len) {
  if (len < WUD_CONTROL_PACKET_LEN) return;  // gói không hợp lệ
  // Byte 4 (v6): PWM của mức tốc độ. Web cũ gửi 4 byte -> 255. 0 coi như 255.
  _speedPwm = (len >= WUD_CONTROL_SPEED_LEN && d[4]) ? d[4] : 255;
  // Byte 5 (v8): 4 nút D-pad. Web cũ không gửi -> 0.
  _dpad = len >= WUD_CONTROL_FULL_LEN ? (d[5] & 0x0F) : 0;
  _packet = (uint32_t)d[0] | ((uint32_t)d[1] << 8) | ((uint32_t)d[2] << 16) | ((uint32_t)d[3] << 24);
  _packetMs = millis();
  _packetCount++;
  _hasPacket = true;
}

void WUD_Car::_bleConfig(const uint8_t* d, size_t len) {
  if (len < WUD_CONFIG_V1_LEN) return;
  if (len > WUD_CONFIG_PACKET_LEN) len = WUD_CONFIG_PACKET_LEN;
  portENTER_CRITICAL(&g_cfgMux);
  memcpy(_cfgPending, d, len);
  _cfgPendingLen = len;
  _cfgHasPending = true;
  portEXIT_CRITICAL(&g_cfgMux);
}

void WUD_Car::_bleTest(const uint8_t* d, size_t len) {
  if (len < WUD_TEST_PACKET_LEN) return;
  _testPacket = (uint16_t)d[0] | ((uint16_t)d[1] << 8);
  _testMs = millis();
  _hasTest = true;
}

// ----------------------------------------------------------------------------
// 2. Nhận dữ liệu

void WUD_Car::update() {
  uint32_t now = millis();
  _data.changed = false;
  _data.pressed = 0;
  _data.released = 0;
  _data.configChanged = false;
  if (_serial) pollSerial(now);

  bool conn = _connectedRaw;
  if (conn && !_data.connected) {
    _data.connected = true;
    logf(_serial ? "[BT] Da ket noi (Bluetooth Classic): %s\n" : "[BLE] Da ket noi: %s\n", _name);
    if (_onConnect) _onConnect();
  } else if (!conn && _data.connected) {
    _data.connected = false;
    enterFailsafe(WUD_StopReason::Disconnect);
    logf(_serial ? "[BT] Mat ket noi (khong nhan duoc du lieu)\n" : "[BLE] Mat ket noi, dang phat song lai\n");
    if (_onDisconnect) _onDisconnect();
  }

  processConfig();

  if (_data.connected && _hasPacket) {
    uint32_t lastMs = _packetMs;
    // lastMs có thể mới hơn `now` nếu gói đến ngay sau khi đọc millis()
    uint32_t elapsed = (int32_t)(now - lastMs) > 0 ? now - lastMs : 0;
    if (elapsed > FAILSAFE_TIMEOUT_MS) {
      if (!_data.failsafe) enterFailsafe(WUD_StopReason::Timeout);
    } else {
      if (_data.failsafe) {
        _data.failsafe = false;
        logf("[SAFE] Nhan lenh tro lai\n");
      }
      uint32_t p = _packet;
      _data.lastPacketMs = lastMs;
      _data.packets = _packetCount;
      uint8_t pwm = _speedPwm;
      if (pwm != _data.speedPwm && _debugMode) logf("[CMD] muc toc do: PWM %u\n", pwm);
      _data.speedPwm = pwm;
      uint16_t buttons = (uint16_t)((p >> 24) & 0xFF) | ((uint16_t)_dpad.load() << 8);  // D-pad = bit 8..11
      applyControl((uint8_t)(p & 0xFF), (int8_t)clamp100((int8_t)((p >> 16) & 0xFF)),
                   (int8_t)clamp100((int8_t)((p >> 8) & 0xFF)), buttons);
    }
  } else if (_data.connected && !_data.failsafe) {
    enterFailsafe(WUD_StopReason::Timeout);
  }

  processTest(now);

  uint32_t sinceTelemetry = now - _lastTelemetryMs;
  if (_data.connected && (sinceTelemetry >= TELEMETRY_INTERVAL_MS || (_pwmDirty && sinceTelemetry >= PWM_REPORT_MIN_MS))) {
    _lastTelemetryMs = now;
    sendTelemetry();
  }
  updateLed(now);
}

// So với gói trước: chỉ báo thay đổi khi x, y hoặc nút khác đi (seq không tính).
void WUD_Car::applyControl(uint8_t seq, int8_t x, int8_t y, uint16_t flags) {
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

  if (_debugMode) {  // DebugMode = 0 -> không in dữ liệu nhận được
    char a[112], b[112];
    if (_data.pressed || _data.released) {
      logf("[BTN] nhan=%s tha=%s\n", buttonList(_data.pressed, a, sizeof a),
           buttonList(_data.released, b, sizeof b));
    }
    uint32_t now = millis();
    if (now - _lastLogMs >= LOG_INTERVAL_MS) {
      _lastLogMs = now;
      logf("[CMD] seq=%3u x=%4d y=%4d btn=%s\n", seq, x, y, buttonList(flags, a, sizeof a));
    }
  }
  if (_onChange) _onChange();
}

// Mất lệnh: thả mọi nút, x = y = 0. Code của bạn nên dừng động cơ khi data().failsafe = true.
void WUD_Car::enterFailsafe(WUD_StopReason reason) {
  _data.failsafe = true;
  bool changed = _data.x != 0 || _data.y != 0 || _data.buttons != 0;
  _data.released |= _data.buttons;
  _data.x = 0;
  _data.y = 0;
  _data.buttons = 0;
  logf("[SAFE] Mat lenh: %s\n", STOP_REASONS[(uint8_t)reason]);
  if (changed) {
    _data.changed = true;
    if (_onChange) _onChange();
  }
}

// Nút KIỂM TRA trên web: chỉ ghi vào data() (bánh nào, tốc độ bao nhiêu), không chạy động cơ.
// Hết gói TEST quá TEST_TIMEOUT_MS, nhận 0xFF hoặc mất kết nối -> testActive = false.
void WUD_Car::processTest(uint32_t now) {
  uint8_t wheel = WUD_TEST_STOP;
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
      logf("[TEST] Web yeu cau chay thu banh %s, toc do %d\n", WHEEL_NAMES[wheel], speed);
    }
    _data.testActive = true;
    _data.testWheel = wheel;
    _data.testSpeed = (int8_t)speed;
  } else if (_data.testActive) {
    _data.testActive = false;
    _data.testWheel = WUD_TEST_STOP;
    _data.testSpeed = 0;
    _hasTest = false;
    logf("[TEST] Dung chay thu\n");
  }
}

// ----------------------------------------------------------------------------
// 3. Ô CONFIG

void WUD_Car::processConfig() {
  uint8_t raw[WUD_CONFIG_PACKET_LEN];
  size_t len = 0;
  bool has;
  portENTER_CRITICAL(&g_cfgMux);
  has = _cfgHasPending;
  if (has) {
    memcpy(raw, _cfgPending, sizeof(raw));
    len = _cfgPendingLen;
  }
  _cfgHasPending = false;
  portEXIT_CRITICAL(&g_cfgMux);
  if (!has) return;

  WUD_Config c = _data.config;
  if (!decodeConfig(raw, len, c)) {
    logf("[CFG] Bo qua: phien ban cau hinh %u khong ho tro\n", raw[0]);
    return;
  }
  _data.config = c;
  _data.configChanged = true;
  saveConfig();
  uint8_t out[WUD_CONFIG_PACKET_LEN];
  encodeConfig(_data.config, out);
  if (_configChar) _configChar->setValue(out, sizeof(out));
  logf("[CFG] trim FL=%u FR=%u BL=%u BR=%u minPwm=%u dao=0x%X xoay=%u ma tran=%s\n", c.trim[0], c.trim[1],
       c.trim[2], c.trim[3], c.minPwm, c.invertMask, c.turnSpeed, c.customMatrix ? "tuy chinh" : "mac dinh");
  if (_onConfigChange) _onConfigChange();
}

void WUD_Car::loadConfig() {
  Preferences prefs;
  if (!prefs.begin(PREFS_NS, true)) return;  // chưa có gì trong flash
  uint8_t raw[WUD_CONFIG_PACKET_LEN];
  size_t n = prefs.getBytesLength(PREFS_KEY);  // 8 byte (v1, bản cũ) hoặc 12 byte (v2)
  if (n >= WUD_CONFIG_V1_LEN && n <= sizeof(raw) && prefs.getBytes(PREFS_KEY, raw, n) == n) {
    decodeConfig(raw, n, _data.config);
  }
  prefs.end();
}

void WUD_Car::saveConfig() {
  Preferences prefs;
  if (!prefs.begin(PREFS_NS, false)) return;
  uint8_t raw[WUD_CONFIG_PACKET_LEN];
  encodeConfig(_data.config, raw);
  prefs.putBytes(PREFS_KEY, raw, sizeof(raw));
  prefs.end();
}

// ----------------------------------------------------------------------------
// Telemetry, LED, pin

uint16_t WUD_Car::readBatteryMv() {
  if (_batPin < 0) return 0;
  return (uint16_t)(analogReadMilliVolts(_batPin) * _batRatio);
}

void WUD_Car::reportPwm(int fl, int fr, int bl, int br) {
  const int v[4] = {fl, fr, bl, br};
  for (int i = 0; i < 4; i++) {
    int16_t c = (int16_t)(v[i] > 255 ? 255 : (v[i] < -255 ? -255 : v[i]));
    if (c != _pwm[i] || !_pwmReported) _pwmDirty = true;
    _pwm[i] = c;
  }
  _pwmReported = true;
}

void WUD_Car::sendTelemetry() {
  if (!_telemetryChar && !_serial) return;
  uint16_t mv = readBatteryMv();
  uint8_t buf[WUD_TELEMETRY_PWM_LEN] = {
      (uint8_t)(mv & 0xFF),
      (uint8_t)(mv >> 8),
      (uint8_t)((_data.failsafe ? WUD_TELEMETRY_FAILSAFE : 0) | WUD_TELEMETRY_SPEED_PWM |
                (_pwmReported ? WUD_TELEMETRY_PWM_REPORT : 0)),
      _data.seq,
  };
  uint8_t len = WUD_TELEMETRY_PACKET_LEN;
  if (_pwmReported) {  // v7: |PWM| từng bánh + byte chiều
    uint8_t dir = 0;
    for (int i = 0; i < 4; i++) {
      buf[4 + i] = (uint8_t)abs(_pwm[i]);
      if (_pwm[i] < 0) dir |= 1 << i;
    }
    buf[8] = dir;
    len = WUD_TELEMETRY_PWM_LEN;
  }
  _pwmDirty = false;
  if (_serial) {
    wudWriteFrame(*_serial, WUD_FRAME_TELEMETRY, buf, len);
    return;
  }
  _telemetryChar->setValue(buf, len);
  _telemetryChar->notify();
}

void WUD_Car::updateLed(uint32_t now) {
  if (_ledPin < 0) return;
  bool on;
  if (!_data.connected) on = (now / LED_SLOW_MS) % 2;      // chờ kết nối
  else if (_data.failsafe) on = (now / LED_FAST_MS) % 2;   // đã kết nối nhưng chưa có lệnh
  else on = true;                                          // đang nhận lệnh
  digitalWrite(_ledPin, on ? HIGH : LOW);
}

// ----------------------------------------------------------------------------
// Bluetooth Classic (beginSerial): đọc frame từ UART, đưa vào cùng đường xử lý với BLE.

void WUD_Car::pollSerial(uint32_t now) {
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

void WUD_Car::handleFrame(uint8_t type, const uint8_t* d, uint8_t len) {
  switch (type) {
    case WUD_FRAME_CONTROL:
      _bleControl(d, len);
      break;
    case WUD_FRAME_CONFIG:
      _bleConfig(d, len);
      processConfig();  // áp dụng ngay để lần CONFIG_READ ngay sau trả giá trị mới
      break;
    case WUD_FRAME_CONFIG_READ: {
      uint8_t out[WUD_CONFIG_PACKET_LEN];
      encodeConfig(_data.config, out);
      wudWriteFrame(*_serial, WUD_FRAME_CONFIG, out, sizeof(out));
      break;
    }
    case WUD_FRAME_TEST:
      _bleTest(d, len);
      break;
    case WUD_FRAME_HELLO: {
      uint8_t out[2 + sizeof(_name)];
      out[0] = WUD_PROTOCOL_VERSION;
      out[1] = WUD_HELLO_CAP_CONFIG | WUD_HELLO_CAP_TEST;
      uint8_t n = (uint8_t)strnlen(_name, sizeof(_name));
      memcpy(out + 2, _name, n);
      wudWriteFrame(*_serial, WUD_FRAME_HELLO, out, (uint8_t)(2 + n));
      break;
    }
    default:
      break;
  }
}
