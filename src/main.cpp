#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <WebServer.h>
#include <PubSubClient.h>
#include <vector>

#include "Config.h"
#include "DeviceStorage.h"
#include "Rfm69Radio.h"
#include "DualRadioScheduler.h"
#include "ProtocolDecoders.h"
#include "MqttDiscovery.h"
#include "WebDashboard.h"

GatewayConfig gatewayConfig;
WebServer server(80);
WiFiClient espClient;
PubSubClient mqttClient(espClient);

Rfm69Radio radio;
RadioDiagnostics diagnostics;
DualRadioScheduler scheduler;

std::vector<LaCrosseSensor> lacrosseSensors;
std::vector<EC3000Device> ec3000Devices;

LaCrosseDecoderWrapper lacrosseDecoder(radio, diagnostics, lacrosseSensors);
EC3000Decoder ec3000Decoder(radio, diagnostics, ec3000Devices);

uint32_t radioSettledAfterMs = 0;
uint32_t lastRfModuleCheckMs = 0;
uint32_t lastMqttAttemptMs = 0;
uint32_t lastDiagPublishMs = 0;
bool rfmPresent = false;
constexpr uint32_t RF_MODULE_CHECK_INTERVAL_MS = 5000;

uint32_t buildExpectedLaCrosseMask() {
  uint32_t mask = 0;
  for (size_t i = 0; i < lacrosseSensors.size() && i < 32; i++) {
    if (lacrosseSensors[i].enabled &&
        isSensorAccepted(gatewayConfig.sensorFilterMode, gatewayConfig.lacrosseFilterIds,
                         lacrosseSensors[i].rfId, 10)) {
      mask |= (1UL << i);
    }
  }
  return mask;
}

void switchRadioHardwareTo(RadioMode targetMode) {
  if (!rfmPresent) return;
  radio.enterStandbyAndFlush();
  lacrosseDecoder.reset();
  ec3000Decoder.reset();

  if (targetMode == RadioMode::LACROSSE) {
    radio.applyLaCrosseProfile(gatewayConfig.rxBwReg);
  } else {
    radio.applyEC3000Profile();
  }

  while (radio.readReg(REG_IRQFLAGS2) & IRQ2_FIFONOTEMPTY) {
    radio.readReg(REG_FIFO);
  }
  delayMicroseconds(500);
  diagnostics.noiseFloorDbm = radio.readRssiDbm();
  radioSettledAfterMs = millis() + 3;
}

void checkRfModule(uint32_t now) {
  if (now - lastRfModuleCheckMs < RF_MODULE_CHECK_INTERVAL_MS) return;
  lastRfModuleCheckMs = now;

  bool wasPresent = rfmPresent;
  rfmPresent = radio.isDetected(&diagnostics.rfModuleVersion);
  diagnostics.rfModuleConnected = rfmPresent;

  if (rfmPresent != wasPresent) {
    if (rfmPresent) {
      Serial.printf("RFM69 responding again (version 0x%02X)\n", diagnostics.rfModuleVersion);
      switchRadioHardwareTo(scheduler.mode);
    } else {
      Serial.println("RFM69 is not responding");
    }
  }
}

void setup() {
  Serial.begin(115200);
  loadGatewayConfig(gatewayConfig);
  scheduler.maxLaCrosseWindowMs = gatewayConfig.lacrosseWindowMs;
  scheduler.ec3000WindowMs = gatewayConfig.ec3000WindowMs;
  DeviceStorage::loadLaCrosseList(lacrosseSensors);
  DeviceStorage::loadEC3000List(ec3000Devices);

  SPI.begin(gatewayConfig.pinSck, gatewayConfig.pinMiso, gatewayConfig.pinMosi, gatewayConfig.pinNss);
  radio.begin(gatewayConfig.pinNss, gatewayConfig.pinReset);
  rfmPresent = radio.isDetected(&diagnostics.rfModuleVersion);
  diagnostics.rfModuleConnected = rfmPresent;
  lastRfModuleCheckMs = millis();
  if (rfmPresent) {
    Serial.printf("RFM69 detected (version 0x%02X)\n", diagnostics.rfModuleVersion);
  } else {
    Serial.println("RFM69 not detected or not responding on SPI");
  }

  scheduler.onModeChangeCallback = switchRadioHardwareTo;
  lacrosseDecoder.acceptSensor = [](uint16_t id) {
    if (battSession.active) return true;
    return isSensorAccepted(gatewayConfig.sensorFilterMode, gatewayConfig.lacrosseFilterIds, id, 10);
  };
  ec3000Decoder.acceptSensor = [](uint16_t id) {
    return isSensorAccepted(gatewayConfig.sensorFilterMode, gatewayConfig.ec3000FilterIds, id, 16);
  };
  lacrosseDecoder.onValidReading = [](size_t idx, const LaCrosseSensor& s) {
    MqttDiscovery::publishLaCrosseState(mqttClient, gatewayConfig, s);
    scheduler.notifyLaCrosseSensorReceived((uint8_t)idx);
  };
  ec3000Decoder.onValidReading = [](const EC3000Device& d) {
    MqttDiscovery::publishEC3000State(mqttClient, gatewayConfig, d);
  };

  if (rfmPresent) {
    uint32_t mask = buildExpectedLaCrosseMask();
    if (mask == 0) scheduler.switchToLaCrosse(0);
    else scheduler.switchToEC3000(false);
  }

  if (gatewayConfig.wifiSsid.length() > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(gatewayConfig.wifiSsid.c_str(), gatewayConfig.wifiPass.c_str());
  } else {
    WiFi.softAP("RF868-Gateway", "rf868setup");
  }

  mqttClient.setServer(gatewayConfig.mqttHost.c_str(), gatewayConfig.mqttPort);
  mqttClient.setBufferSize(1024);

  setupWebServerRoutes(server, gatewayConfig, mqttClient, scheduler, diagnostics, lacrosseSensors, ec3000Devices);
  server.begin();
}

void loop() {
  uint32_t now = millis();
  server.handleClient();

  if (WiFi.status() == WL_CONNECTED && gatewayConfig.mqttHost.length() > 0) {
    if (!mqttClient.connected()) {
      if (now - lastMqttAttemptMs > 5000) {
        lastMqttAttemptMs = now;
        String lwtTopic = gatewayConfig.baseTopic + "/status";
        if (mqttClient.connect("rf868-dual-gw", gatewayConfig.mqttUser.c_str(),
                               gatewayConfig.mqttPass.c_str(), lwtTopic.c_str(), 1, true, "offline")) {
          mqttClient.publish(lwtTopic.c_str(), "online", true);
          MqttDiscovery::publishGatewayDiscovery(mqttClient, gatewayConfig);
          for (const auto& s : lacrosseSensors) {
            if (s.enabled) {
              MqttDiscovery::publishLaCrosseDiscovery(mqttClient, gatewayConfig, s);
              if (s.lastSeenMs != 0) {
                MqttDiscovery::publishLaCrosseState(mqttClient, gatewayConfig, s);
              }
            } else {
              MqttDiscovery::clearLaCrosseDiscovery(mqttClient, gatewayConfig, s);
            }
          }
          for (const auto& d : ec3000Devices) {
            if (d.enabled) {
              MqttDiscovery::publishEC3000Discovery(mqttClient, gatewayConfig, d);
              if (d.lastSeenMs != 0) {
                MqttDiscovery::publishEC3000State(mqttClient, gatewayConfig, d);
              }
            } else {
              MqttDiscovery::clearEC3000Discovery(mqttClient, gatewayConfig, d);
            }
          }
        }
      }
    } else {
      mqttClient.loop();
      if (now - lastDiagPublishMs > 30000) {
        lastDiagPublishMs = now;
        MqttDiscovery::publishBridgeDiagnostics(mqttClient, gatewayConfig, scheduler, diagnostics);
      }
    }
  }

  checkRfModule(now);
  if (!rfmPresent) return;
  scheduler.tick(buildExpectedLaCrosseMask());
  if ((int32_t)(now - radioSettledAfterMs) < 0) return;

  uint8_t irq2 = radio.readReg(REG_IRQFLAGS2);
  if (irq2 & IRQ2_FIFOOVERRUN) {
    radio.writeReg(REG_IRQFLAGS2, IRQ2_FIFOOVERRUN);
    if (scheduler.mode == RadioMode::LACROSSE) lacrosseDecoder.reset();
    else ec3000Decoder.reset();
    return;
  }

  uint8_t bytesRead = 0;
  while ((radio.readReg(REG_IRQFLAGS2) & IRQ2_FIFONOTEMPTY) && bytesRead < 64) {
    uint8_t b = radio.readReg(REG_FIFO);
    bytesRead++;
    if (scheduler.mode == RadioMode::LACROSSE) {
      lacrosseDecoder.processFifoByte(b);
      if (scheduler.mode != RadioMode::LACROSSE) break;
    } else {
      ec3000Decoder.processFifoByte(b);
    }
  }
}
