#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <vector>
#include "Config.h"

#pragma pack(push, 1)
struct StoredLaCrosseSensor {
  uint8_t logicalId;
  uint8_t currentRfId;
  uint8_t enabled;
  uint8_t hasHumidity;
  char name[32];
};

struct StoredEC3000Device {
  uint16_t id;
  uint8_t enabled;
  char name[32];
};
#pragma pack(pop)

class DeviceStorage {
public:
  static void saveEC3000List(const std::vector<EC3000Device>& devices) {
    Preferences prefs;
    if (!prefs.begin("ec3000_cfg", false)) return;
    uint16_t count = min<size_t>(devices.size(), 32);
    prefs.putUShort("count", count);
    for (uint16_t i = 0; i < count; i++) {
      StoredEC3000Device item{};
      item.id = devices[i].id;
      item.enabled = devices[i].enabled ? 1 : 0;
      strlcpy(item.name, devices[i].name.c_str(), sizeof(item.name));
      char key[12];
      snprintf(key, sizeof(key), "dev_%u", i);
      prefs.putBytes(key, &item, sizeof(item));
    }
    prefs.end();
  }

  static void loadEC3000List(std::vector<EC3000Device>& devices) {
    devices.clear();
    Preferences prefs;
    if (!prefs.begin("ec3000_cfg", true)) return;
    uint16_t count = min<uint16_t>(prefs.getUShort("count", 0), 32);
    for (uint16_t i = 0; i < count; i++) {
      char key[12];
      snprintf(key, sizeof(key), "dev_%u", i);
      StoredEC3000Device item{};
      if (prefs.getBytes(key, &item, sizeof(item)) == sizeof(item)) {
        EC3000Device dev;
        dev.id = item.id;
        dev.enabled = (item.enabled == 1);
        dev.name = String(item.name);
        devices.push_back(dev);
      }
    }
    prefs.end();
  }

  static void saveLaCrosseList(const std::vector<LaCrosseSensor>& sensors) {
    Preferences prefs;
    if (!prefs.begin("lacrosse_cfg", false)) return;
    uint16_t count = min<size_t>(sensors.size(), 32);
    prefs.putUShort("count", count);
    for (uint16_t i = 0; i < count; i++) {
      StoredLaCrosseSensor item{};
      item.logicalId = sensors[i].logicalId;
      item.currentRfId = sensors[i].rfId;
      item.enabled = sensors[i].enabled ? 1 : 0;
      item.hasHumidity = sensors[i].hasHumidity ? 1 : 0;
      strlcpy(item.name, sensors[i].name.c_str(), sizeof(item.name));
      char key[12];
      snprintf(key, sizeof(key), "sen_%u", i);
      prefs.putBytes(key, &item, sizeof(item));
    }
    prefs.end();
  }

  static void loadLaCrosseList(std::vector<LaCrosseSensor>& sensors) {
    sensors.clear();
    Preferences prefs;
    if (!prefs.begin("lacrosse_cfg", true)) return;
    uint16_t count = min<uint16_t>(prefs.getUShort("count", 0), 32);
    for (uint16_t i = 0; i < count; i++) {
      char key[12];
      snprintf(key, sizeof(key), "sen_%u", i);
      StoredLaCrosseSensor item{};
      if (prefs.getBytes(key, &item, sizeof(item)) == sizeof(item)) {
        LaCrosseSensor sen;
        sen.logicalId = item.logicalId;
        sen.rfId = item.currentRfId;
        sen.enabled = (item.enabled == 1);
        sen.hasHumidity = (item.hasHumidity == 1);
        sen.name = String(item.name);
        sensors.push_back(sen);
      }
    }
    prefs.end();
  }
};
