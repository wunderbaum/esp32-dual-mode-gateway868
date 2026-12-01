#pragma once
#include <Arduino.h>
#include <vector>
#include <functional>
#include "Config.h"
#include "Rfm69Radio.h"

class ProtocolDecoder {
public:
  virtual void reset() = 0;
  virtual void processFifoByte(uint8_t rawByte) = 0;
};

// =========================================================================
// 1. LaCrosse TX29DTH-IT Decoder (CRC-8 Polynom 0x31)
// =========================================================================
class LaCrosseDecoderWrapper : public ProtocolDecoder {
private:
  uint8_t packet[5]{};
  uint8_t idx = 0;
  int8_t latchedRssi = -120;

  Rfm69Radio& radio;
  RadioDiagnostics& diag;
  std::vector<LaCrosseSensor>& sensors;

  uint8_t calcCrc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; i++) {
      crc ^= data[i];
      for (uint8_t b = 0; b < 8; b++) {
        crc = (crc & 0x80) ? ((crc << 1) ^ 0x31) : (crc << 1);
      }
    }
    return crc;
  }

public:
  std::function<void(size_t sensorIdx, const LaCrosseSensor&)> onValidReading;
  std::function<bool(uint16_t)> acceptSensor;

  LaCrosseDecoderWrapper(Rfm69Radio& r, RadioDiagnostics& d, std::vector<LaCrosseSensor>& s)
      : radio(r), diag(d), sensors(s) {}

  void reset() override {
    memset(packet, 0, sizeof(packet));
    idx = 0;
  }

  void processFifoByte(uint8_t rawByte) override {
    if (idx == 0) latchedRssi = radio.readRssiDbm();
    packet[idx++] = rawByte;

    if (idx >= 5) {
      if ((packet[0] >> 4) == 0x09 && calcCrc8(packet, 4) == packet[4]) {
        diag.lacrosse.validFrames++;
        diag.lacrosse.lastRssiDbm = latchedRssi;

        uint8_t rfId = ((packet[0] & 0x0F) << 2) | ((packet[1] & 0xC0) >> 6);
        if (acceptSensor && !acceptSensor(rfId)) {
          reset();
          return;
        }
        bool newBatt = (packet[1] & 0x20) != 0;
        uint8_t bcd10 = (packet[1] & 0x0F);
        uint8_t bcd1  = (packet[2] >> 4);
        uint8_t bcd01 = (packet[2] & 0x0F);
        float tempC = (bcd10 * 10.0f + bcd1 + bcd01 * 0.1f) - 40.0f;

        bool battLow = (packet[3] & 0x80) != 0;
        uint8_t hum = (packet[3] & 0x7F);
        bool hasHum = (hum != 0x6A && hum <= 100);

        int foundIdx = -1;
        for (size_t i = 0; i < sensors.size(); i++) {
          if (sensors[i].rfId == rfId) {
            foundIdx = (int)i;
            break;
          }
        }
        if (foundIdx < 0 && sensors.size() < 32) {
          LaCrosseSensor ns;
          ns.logicalId = rfId;
          ns.rfId = rfId;
          ns.enabled = false;
          ns.name = "LaCrosse-" + String(rfId, HEX);
          sensors.push_back(ns);
          foundIdx = (int)sensors.size() - 1;
        }

        if (foundIdx >= 0) {
          LaCrosseSensor& s = sensors[foundIdx];
          s.temperature = tempC;
          s.hasHumidity = hasHum;
          if (hasHum) s.humidity = hum;
          s.batteryLow = battLow;
          s.newBattery = newBatt;
          s.rssi = (s.lastSeenMs == 0) ? latchedRssi : (int8_t)(0.7f * s.rssi + 0.3f * latchedRssi);
          s.lastSeenMs = millis();
          s.temperatureHistory.add(tempC);

          if (onValidReading) onValidReading((size_t)foundIdx, s);
        }
      } else {
        diag.lacrosse.crcErrors++;
      }
      reset();
    }
  }
};

// =========================================================================
// 2. ELV EC3000 Decoder (HDLC Bit-Unstuffing + CRC16-CCITT)
// =========================================================================
class EC3000Decoder : public ProtocolDecoder {
private:
  static constexpr size_t RAW_FRAME_LEN = 64;
  static constexpr size_t DECODED_FRAME_LEN = 47;
  static constexpr size_t CRC_FRAME_LEN = 41;
  uint8_t rawBuffer[RAW_FRAME_LEN]{};
  uint8_t byteIdx = 0;
  int8_t latchedRssi = -120;

  Rfm69Radio& radio;
  RadioDiagnostics& diag;
  std::vector<EC3000Device>& devices;

  static uint8_t parity(uint32_t value) {
    uint8_t result = 0;
    while (value) {
      result ^= 1;
      value &= value - 1;
    }
    return result;
  }

  static void descramble(uint8_t* payload, size_t len) {
    uint32_t state = 0xF185D3AC;
    for (size_t i = 0; i < len; i++) {
      uint8_t input = payload[i];
      uint8_t output = 0;
      for (uint8_t bit = 0; bit < 8; bit++) {
        uint8_t inputBit = (input >> 7) & 1;
        uint8_t outputBit = inputBit ^ parity(state & 0x31801);
        state = (state << 1) | inputBit;
        input <<= 1;
        output = (output << 1) | outputBit;
      }
      payload[i] = output ^ 0xFF;
    }
  }

  static size_t reverseAndUnstuff(uint8_t* bytes, size_t len) {
    size_t outputIndex = 0;
    uint8_t outputByte = 0;
    uint8_t outputBits = 0;
    uint8_t consecutiveOnes = 0;

    for (size_t i = 0; i < len; i++) {
      for (int8_t bitIndex = 7; bitIndex >= 0; bitIndex--) {
        uint8_t bit = (bytes[i] >> bitIndex) & 1;
        if (consecutiveOnes >= 5 && bit == 0) {
          consecutiveOnes = 0;
          continue;
        }
        consecutiveOnes = bit ? consecutiveOnes + 1 : 0;
        outputByte = (outputByte >> 1) | (bit << 7);
        outputBits++;
        if (outputBits == 8) {
          bytes[outputIndex++] = outputByte;
          outputByte = 0;
          outputBits = 0;
        }
      }
    }
    if (outputBits) {
      bytes[outputIndex++] = outputByte >> (8 - outputBits);
    }
    return outputIndex;
  }

  static void shiftPayloadLeft(uint8_t* payload, size_t len, uint8_t shiftBits) {
    size_t byteOffset = shiftBits / 8;
    uint8_t remainder = shiftBits % 8;
    size_t outputLen = len - byteOffset;
    for (size_t i = 0; i + 1 < outputLen; i++) {
      uint16_t pair = ((uint16_t)payload[i + byteOffset] << 8) | payload[i + byteOffset + 1];
      payload[i] = pair >> (8 - remainder);
    }
    payload[outputLen - 1] = payload[len - 1] << remainder;
  }

  static uint16_t calcCrcResidue(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
      crc ^= data[i];
      for (uint8_t bit = 0; bit < 8; bit++) {
        crc = (crc & 1) ? (crc >> 1) ^ 0x8408 : crc >> 1;
      }
    }
    return crc;
  }

  bool decodeAndValidate(const uint8_t* raw, size_t rawLen, uint16_t& deviceId,
                        float& powerW, float& energyKwh) {
    if (rawLen < DECODED_FRAME_LEN) return false;

    uint8_t payload[DECODED_FRAME_LEN];
    memcpy(payload, raw, sizeof(payload));
    descramble(payload, sizeof(payload));

    size_t decodedLen = reverseAndUnstuff(payload + 1, sizeof(payload) - 1);
    if (decodedLen < CRC_FRAME_LEN ||
        calcCrcResidue(payload + 1, CRC_FRAME_LEN) != 0xF0B8) {
      return false;
    }

    shiftPayloadLeft(payload, sizeof(payload), 12);
    if (payload[4] || payload[5] || payload[8] || payload[9] ||
        payload[10] || payload[31] || payload[32]) {
      return false;
    }

    deviceId = ((uint16_t)payload[0] << 8) | payload[1];
    if (deviceId == 0) return false;

    uint64_t consumptionWs =
        ((uint64_t)payload[33] << 36) |
        ((uint64_t)payload[34] << 28) |
        ((uint64_t)(payload[11] & 0x0F) << 24) |
        ((uint64_t)payload[12] << 16) |
        ((uint64_t)payload[13] << 8) |
        payload[14];
    uint16_t powerRaw = ((uint16_t)payload[15] << 8) | payload[16];
    powerW = powerRaw / 10.0f;
    energyKwh = consumptionWs / 3600000.0f;
    return true;
  }

public:
  std::function<void(const EC3000Device&)> onValidReading;
  std::function<bool(uint16_t)> acceptSensor;

  EC3000Decoder(Rfm69Radio& r, RadioDiagnostics& d, std::vector<EC3000Device>& devs)
      : radio(r), diag(d), devices(devs) {}

  void reset() override {
    memset(rawBuffer, 0, sizeof(rawBuffer));
    byteIdx = 0;
  }

  void processFifoByte(uint8_t rawByte) override {
    if (byteIdx == 0) latchedRssi = radio.readRssiDbm();
    rawBuffer[byteIdx++] = rawByte;

    if (byteIdx >= RAW_FRAME_LEN) {
      uint16_t deviceId = 0;
      float powerW = 0;
      float energyKwh = 0;
      if (decodeAndValidate(rawBuffer, RAW_FRAME_LEN, deviceId, powerW, energyKwh)) {
        diag.ec3000.validFrames++;
        diag.ec3000.lastRssiDbm = latchedRssi;

        if (!acceptSensor || acceptSensor(deviceId)) {
          EC3000Device* target = nullptr;
          for (auto& device : devices) {
            if (device.id == deviceId) {
              target = &device;
              break;
            }
          }
          if (!target && devices.size() < 32) {
            EC3000Device newDevice;
            newDevice.id = deviceId;
            newDevice.enabled = false;
            char hexId[5];
            snprintf(hexId, sizeof(hexId), "%04X", deviceId);
            newDevice.name = "EC3000-" + String(hexId);
            devices.push_back(newDevice);
            target = &devices.back();
          }

          if (target) {
            target->powerW = powerW;
            target->energyKwh = energyKwh;
            target->voltageV = 230.0f;
            target->currentA = powerW / 230.0f;
            target->rssi = (target->lastSeenMs == 0) ? latchedRssi : (int8_t)(0.7f * target->rssi + 0.3f * latchedRssi);
            target->lastSeenMs = millis();
            target->powerHistory.add(powerW);
            if (onValidReading) onValidReading(*target);
          }
        }
      } else {
        diag.ec3000.crcErrors++;
      }
      reset();
    }
  }
};