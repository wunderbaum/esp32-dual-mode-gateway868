#pragma once
#include <Arduino.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "Config.h"
#include "DualRadioScheduler.h"

class MqttDiscovery {
public:
  static void publishGatewayDiscovery(PubSubClient& mqtt, const GatewayConfig& cfg) {
    String topic = cfg.discoveryPrefix + "/sensor/rf868_gw_ec3000_dwell/config";
    JsonDocument doc;
    doc["name"] = "EC3000 Empfangsanteil";
    doc["unique_id"] = "rf868_gw_ec3000_dwell";
    doc["state_topic"] = cfg.baseTopic + "/bridge/state";
    doc["value_template"] = "{{ value_json.ec3000_dwell_pct }}";
    doc["unit_of_measurement"] = "%";
    doc["entity_category"] = "diagnostic";
    doc["availability_topic"] = cfg.baseTopic + "/status";

    JsonObject dev = doc["device"].to<JsonObject>();
    dev["identifiers"].add("rf868_gateway_main");
    dev["name"] = "868 MHz RFM69 Dual-Gateway";
    dev["model"] = "ESP32 + RFM69CW";
    dev["manufacturer"] = "DIY / wunderbaum";

    String out;
    serializeJson(doc, out);
    mqtt.publish(topic.c_str(), out.c_str(), true);
  }

  static void publishBridgeDiagnostics(PubSubClient& mqtt, const GatewayConfig& cfg,
                                       const DualRadioScheduler& sched, const RadioDiagnostics& diag) {
    uint32_t elapsed = millis() - sched.modeStartMs;
    uint64_t lxMs = sched.totalLaCrosseMs + (sched.mode == RadioMode::LACROSSE ? elapsed : 0);
    uint64_t ecMs = sched.totalEC3000Ms + (sched.mode == RadioMode::EC3000 ? elapsed : 0);
    uint64_t tot = lxMs + ecMs;

    JsonDocument doc;
    doc["active_mode"] = (sched.mode == RadioMode::LACROSSE) ? "LaCrosse" : "EC3000";
    doc["ec3000_dwell_pct"] = tot > 0 ? roundf((1000.0f * ecMs) / tot) / 10.0f : 0.0f;
    doc["lacrosse_dwell_pct"] = tot > 0 ? roundf((1000.0f * lxMs) / tot) / 10.0f : 0.0f;
    doc["noise_floor_dbm"] = diag.noiseFloorDbm;

    String out;
    serializeJson(doc, out);
    mqtt.publish((cfg.baseTopic + "/bridge/state").c_str(), out.c_str(), false);
  }

  static void publishLaCrosseDiscovery(PubSubClient& mqtt, const GatewayConfig& cfg, const LaCrosseSensor& s) {
    String idStr = String(s.logicalId);
    String stateTopic = cfg.baseTopic + "/lacrosse/" + idStr + "/state";
    String availTopic = cfg.baseTopic + "/status";
    String devIdent = "rf868_lx_" + idStr;
    String devName = s.name.length() ? s.name : ("LaCrosse " + idStr);

    auto sendEntity = [&](const char* suffix, const char* name, const char* devClass,
                          const char* unit, const char* tpl, const char* cat = nullptr) {
      JsonDocument doc;
      doc["name"] = name;
      doc["unique_id"] = devIdent + "_" + suffix;
      doc["state_topic"] = stateTopic;
      doc["value_template"] = tpl;
      if (devClass) doc["device_class"] = devClass;
      if (unit) doc["unit_of_measurement"] = unit;
      if (cat) doc["entity_category"] = cat;
      else doc["state_class"] = "measurement";
      doc["availability_topic"] = availTopic;

      JsonObject dev = doc["device"].to<JsonObject>();
      dev["identifiers"].add(devIdent);
      dev["via_device"] = "rf868_gateway_main";
      dev["name"] = devName;
      dev["model"] = "LaCrosse TX29DTH-IT";
      dev["manufacturer"] = "LaCrosse / Technoline";

      String out;
      serializeJson(doc, out);
      String discTopic = cfg.discoveryPrefix + "/sensor/" + devIdent + "_" + suffix + "/config";
      mqtt.publish(discTopic.c_str(), out.c_str(), true);
    };

    sendEntity("temp", "Temperatur", "temperature", "°C", "{{ value_json.temperature }}");
    if (s.hasHumidity) {
      sendEntity("hum", "Luftfeuchtigkeit", "humidity", "%", "{{ value_json.humidity }}");
    }
    sendEntity("rssi", "Signalstärke", "signal_strength", "dBm", "{{ value_json.rssi }}", "diagnostic");
  }

  static void publishLaCrosseState(PubSubClient& mqtt, const GatewayConfig& cfg, const LaCrosseSensor& s) {
    if (!s.enabled || !mqtt.connected()) return;
    JsonDocument doc;
    doc["id"] = s.rfId;
    doc["logical_id"] = s.logicalId;
    doc["name"] = s.name.length() ? s.name : ("LaCrosse " + String(s.logicalId));
    doc["temperature"] = roundf(s.temperature * 10.0f) / 10.0f;
    if (s.hasHumidity) doc["humidity"] = s.humidity;
    doc["battery_low"] = s.batteryLow;
    doc["rssi"] = s.rssi;

    String out;
    serializeJson(doc, out);
    String topic = cfg.baseTopic + "/lacrosse/" + String(s.logicalId) + "/state";
    mqtt.publish(topic.c_str(), out.c_str(), true);
  }

  static void clearLaCrosseDiscovery(PubSubClient& mqtt, const GatewayConfig& cfg,
                                     const LaCrosseSensor& s) {
    String idStr = String(s.logicalId);
    String devIdent = "rf868_lx_" + idStr;
    const char* suffixes[] = {"temp", "hum", "rssi"};
    for (const char* suffix : suffixes) {
      String topic = cfg.discoveryPrefix + "/sensor/" + devIdent + "_" + suffix + "/config";
      mqtt.publish(topic.c_str(), "", true);
    }
    String stateTopic = cfg.baseTopic + "/lacrosse/" + idStr + "/state";
    mqtt.publish(stateTopic.c_str(), "", true);
  }

  static void publishEC3000Discovery(PubSubClient& mqtt, const GatewayConfig& cfg, const EC3000Device& d) {
    char hexId[5];
    snprintf(hexId, sizeof(hexId), "%04x", d.id);
    String stateTopic = cfg.baseTopic + "/ec3000/" + String(hexId) + "/state";
    String availTopic = cfg.baseTopic + "/status";
    String devIdent = "rf868_ec_" + String(hexId);
    String devName = d.name.length() ? d.name : ("EC3000 " + String(hexId));

    auto sendEntity = [&](const char* suffix, const char* name, const char* devClass,
                          const char* stateClass, const char* unit, const char* tpl, const char* cat = nullptr) {
      JsonDocument doc;
      doc["name"] = name;
      doc["unique_id"] = devIdent + "_" + suffix;
      doc["state_topic"] = stateTopic;
      doc["value_template"] = tpl;
      if (devClass) doc["device_class"] = devClass;
      if (stateClass) doc["state_class"] = stateClass;
      if (unit) doc["unit_of_measurement"] = unit;
      if (cat) doc["entity_category"] = cat;
      doc["availability_topic"] = availTopic;

      JsonObject dev = doc["device"].to<JsonObject>();
      dev["identifiers"].add(devIdent);
      dev["via_device"] = "rf868_gateway_main";
      dev["name"] = devName;
      dev["model"] = "ELV EC3000";
      dev["manufacturer"] = "ELV / Voltcraft";

      String out;
      serializeJson(doc, out);
      String discTopic = cfg.discoveryPrefix + "/sensor/" + devIdent + "_" + suffix + "/config";
      mqtt.publish(discTopic.c_str(), out.c_str(), true);
    };

    sendEntity("power", "Leistung", "power", "measurement", "W", "{{ value_json.power }}");
    sendEntity("energy", "Energie", "energy", "total_increasing", "kWh", "{{ value_json.energy }}");
    sendEntity("voltage", "Spannung", "voltage", "measurement", "V", "{{ value_json.voltage }}");
    sendEntity("current", "Strom", "current", "measurement", "A", "{{ value_json.current }}");
    sendEntity("rssi", "Signalstärke", "signal_strength", nullptr, "dBm", "{{ value_json.rssi }}", "diagnostic");
  }

  static void clearEC3000Discovery(PubSubClient& mqtt, const GatewayConfig& cfg, const EC3000Device& d) {
    char hexId[5];
    snprintf(hexId, sizeof(hexId), "%04x", d.id);
    String devIdent = "rf868_ec_" + String(hexId);
    const char* suffixes[] = {"power", "energy", "voltage", "current", "rssi"};
    for (const char* s : suffixes) {
      String discTopic = cfg.discoveryPrefix + "/sensor/" + devIdent + "_" + s + "/config";
      mqtt.publish(discTopic.c_str(), "", true);
    }
    String stateTopic = cfg.baseTopic + "/ec3000/" + String(hexId) + "/state";
    mqtt.publish(stateTopic.c_str(), "", true);
  }

  static void publishEC3000State(PubSubClient& mqtt, const GatewayConfig& cfg, const EC3000Device& d) {
    if (!d.enabled || !mqtt.connected()) return;
    char hexId[5];
    snprintf(hexId, sizeof(hexId), "%04x", d.id);
    JsonDocument doc;
    doc["name"] = d.name.length() ? d.name : ("EC3000 " + String(hexId));
    doc["power"] = roundf(d.powerW * 10.0f) / 10.0f;
    doc["energy"] = roundf(d.energyKwh * 1000.0f) / 1000.0f;
    doc["voltage"] = roundf(d.voltageV * 10.0f) / 10.0f;
    doc["current"] = roundf(d.currentA * 100.0f) / 100.0f;
    doc["rssi"] = d.rssi;

    String out;
    serializeJson(doc, out);
    String topic = cfg.baseTopic + "/ec3000/" + String(hexId) + "/state";
    mqtt.publish(topic.c_str(), out.c_str(), true);
  }
};
