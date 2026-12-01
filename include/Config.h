#pragma once
#include <Arduino.h>
#include <Preferences.h>

#ifndef DEFAULT_LACROSSE_WINDOW_MS
#define DEFAULT_LACROSSE_WINDOW_MS 15000
#endif
#ifndef DEFAULT_EC3000_WINDOW_MS
#define DEFAULT_EC3000_WINDOW_MS 75000
#endif

#ifndef RADIO_PIN_SCK
#define RADIO_PIN_SCK 18
#define RADIO_PIN_MISO 19
#define RADIO_PIN_MOSI 23
#define RADIO_PIN_NSS 5
#define RADIO_PIN_RESET 27
#define RADIO_PIN_DIO0 26
#endif

enum class SensorFilterMode : uint8_t {
  FILTER_NONE,
  FILTER_ALLOW_ONLY,
  FILTER_DENY_LIST
};

struct GatewayConfig {
  String wifiSsid = "";
  String wifiPass = "";
  String mqttHost = "";
  uint16_t mqttPort = 1883;
  String mqttUser = "";
  String mqttPass = "";
  String baseTopic = "rf868-gateway";
  String discoveryPrefix = "homeassistant";
  String otaPassword = "admin";

  uint32_t lacrosseWindowMs = DEFAULT_LACROSSE_WINDOW_MS;
  uint32_t ec3000WindowMs = DEFAULT_EC3000_WINDOW_MS;
  SensorFilterMode sensorFilterMode = SensorFilterMode::FILTER_NONE;
  String lacrosseFilterIds = "";
  String ec3000FilterIds = "";

  uint8_t pinSck = RADIO_PIN_SCK;
  uint8_t pinMiso = RADIO_PIN_MISO;
  uint8_t pinMosi = RADIO_PIN_MOSI;
  uint8_t pinNss = RADIO_PIN_NSS;
  uint8_t pinReset = RADIO_PIN_RESET;
  uint8_t pinDio0 = RADIO_PIN_DIO0;
  uint8_t rxBwReg = 0x42; // 0x42 = ~125 kHz, 0x41 = ~250 kHz
};

inline bool sensorIdListContains(const String& list, uint16_t id, uint8_t base) {
  int start = 0;
  while (start <= list.length()) {
    int end = list.indexOf(',', start);
    if (end < 0) end = list.length();
    String item = list.substring(start, end);
    item.trim();
    if (item.length() > 0) {
      char* parsedEnd = nullptr;
      unsigned long parsed = strtoul(item.c_str(), &parsedEnd, base);
      if (parsedEnd != item.c_str() && *parsedEnd == '\0' && parsed == id) return true;
    }
    if (end == list.length()) break;
    start = end + 1;
  }
  return false;
}

inline bool validateSensorIdList(const String& list, uint16_t maxId, uint8_t base) {
  if (list.length() > 128) return false;
  int start = 0;
  while (start < list.length()) {
    int end = list.indexOf(',', start);
    if (end < 0) end = list.length();
    String item = list.substring(start, end);
    item.trim();
    if (item.length() == 0) return false;
    char* parsedEnd = nullptr;
    unsigned long parsed = strtoul(item.c_str(), &parsedEnd, base);
    if (parsedEnd == item.c_str() || *parsedEnd != '\0' || parsed > maxId) return false;
    if (end == list.length()) return true;
    start = end + 1;
  }
  return list.length() == 0;
}

inline String replaceSensorIdInList(const String& list, uint16_t oldId, uint16_t newId, uint8_t base) {
  String replaced;
  int start = 0;
  while (start < list.length()) {
    int end = list.indexOf(',', start);
    if (end < 0) end = list.length();
    String item = list.substring(start, end);
    item.trim();
    char* parsedEnd = nullptr;
    unsigned long parsed = strtoul(item.c_str(), &parsedEnd, base);
    if (parsedEnd != item.c_str() && *parsedEnd == '\0' && parsed == oldId) {
      item = base == 16 ? String(newId, HEX) : String(newId);
    }
    if (replaced.length() > 0) replaced += ",";
    replaced += item;
    if (end == list.length()) break;
    start = end + 1;
  }
  return replaced;
}

inline bool isSensorAccepted(SensorFilterMode mode, const String& ids, uint16_t id, uint8_t base) {
  if (mode == SensorFilterMode::FILTER_NONE) return true;
  bool listed = sensorIdListContains(ids, id, base);
  return mode == SensorFilterMode::FILTER_ALLOW_ONLY ? listed : !listed;
}

constexpr uint8_t READING_HISTORY_CAPACITY = 24;

struct ReadingHistory {
  float values[READING_HISTORY_CAPACITY]{};
  uint8_t next = 0;
  uint8_t count = 0;

  void add(float value) {
    values[next] = value;
    next = (next + 1) % READING_HISTORY_CAPACITY;
    if (count < READING_HISTORY_CAPACITY) count++;
  }

  float at(uint8_t index) const {
    uint8_t first = (next + READING_HISTORY_CAPACITY - count) % READING_HISTORY_CAPACITY;
    return values[(first + index) % READING_HISTORY_CAPACITY];
  }
};

struct LaCrosseSensor {
  uint8_t logicalId = 0;
  uint8_t rfId = 0;
  bool enabled = false;
  bool hasHumidity = true;
  String name = "";

  float temperature = NAN;
  uint8_t humidity = 0;
  bool batteryLow = false;
  bool newBattery = false;
  int8_t rssi = -120;
  uint32_t lastSeenMs = 0;
  ReadingHistory temperatureHistory;
};

struct EC3000Device {
  uint16_t id = 0;
  bool enabled = false;
  String name = "";

  float powerW = 0.0f;
  float energyKwh = 0.0f;
  float voltageV = 0.0f;
  float currentA = 0.0f;
  int8_t rssi = -120;
  uint32_t lastSeenMs = 0;
  ReadingHistory powerHistory;
};

struct ProtocolStats {
  uint32_t validFrames = 0;
  uint32_t crcErrors = 0;
  int8_t lastRssiDbm = -120;

  float successRatePct() const {
    uint32_t total = validFrames + crcErrors;
    return total > 0 ? (100.0f * validFrames / total) : 100.0f;
  }
};

struct RadioDiagnostics {
  ProtocolStats lacrosse;
  ProtocolStats ec3000;
  int8_t noiseFloorDbm = -115;
  bool rfModuleConnected = false;
  uint8_t rfModuleVersion = 0;
};

inline void loadGatewayConfig(GatewayConfig& cfg) {
  Preferences p;
  if (!p.begin("gw_sys", true)) return;
  cfg.wifiSsid = p.getString("ssid", "");
  cfg.wifiPass = p.getString("wpass", "");
  cfg.mqttHost = p.getString("mhost", "");
  cfg.mqttPort = p.getUShort("mport", 1883);
  cfg.mqttUser = p.getString("muser", "");
  cfg.mqttPass = p.getString("mpass", "");
  cfg.baseTopic = p.getString("btopic", "rf868-gateway");
  cfg.discoveryPrefix = p.getString("dpref", "homeassistant");
  cfg.otaPassword = p.getString("otapass", "admin");
  cfg.lacrosseWindowMs = p.getULong("lxwindow", DEFAULT_LACROSSE_WINDOW_MS);
  cfg.ec3000WindowMs = p.getULong("ecwindow", DEFAULT_EC3000_WINDOW_MS);
  cfg.sensorFilterMode = (SensorFilterMode)p.getUChar("filtermode", (uint8_t)SensorFilterMode::FILTER_NONE);
  if (cfg.sensorFilterMode > SensorFilterMode::FILTER_DENY_LIST) {
    cfg.sensorFilterMode = SensorFilterMode::FILTER_NONE;
  }
  cfg.lacrosseFilterIds = p.getString("lxfilter", "");
  cfg.ec3000FilterIds = p.getString("ecfilter", "");
  if (cfg.lacrosseWindowMs < 1000 || cfg.lacrosseWindowMs > 600000) {
    cfg.lacrosseWindowMs = DEFAULT_LACROSSE_WINDOW_MS;
  }
  if (cfg.ec3000WindowMs < 1000 || cfg.ec3000WindowMs > 600000) {
    cfg.ec3000WindowMs = DEFAULT_EC3000_WINDOW_MS;
  }
  if (!validateSensorIdList(cfg.lacrosseFilterIds, 63, 10)) cfg.lacrosseFilterIds = "";
  if (!validateSensorIdList(cfg.ec3000FilterIds, 0xFFFF, 16)) cfg.ec3000FilterIds = "";
  cfg.rxBwReg = p.getUChar("rxbw", 0x42);
  p.end();
}

inline void saveGatewayConfig(const GatewayConfig& cfg) {
  Preferences p;
  if (!p.begin("gw_sys", false)) return;
  p.putString("ssid", cfg.wifiSsid);
  p.putString("wpass", cfg.wifiPass);
  p.putString("mhost", cfg.mqttHost);
  p.putUShort("mport", cfg.mqttPort);
  p.putString("muser", cfg.mqttUser);
  p.putString("mpass", cfg.mqttPass);
  p.putString("btopic", cfg.baseTopic);
  p.putString("dpref", cfg.discoveryPrefix);
  p.putString("otapass", cfg.otaPassword);
  p.putULong("lxwindow", cfg.lacrosseWindowMs);
  p.putULong("ecwindow", cfg.ec3000WindowMs);
  p.putUChar("filtermode", (uint8_t)cfg.sensorFilterMode);
  p.putString("lxfilter", cfg.lacrosseFilterIds);
  p.putString("ecfilter", cfg.ec3000FilterIds);
  p.putUChar("rxbw", cfg.rxBwReg);
  p.end();
}
