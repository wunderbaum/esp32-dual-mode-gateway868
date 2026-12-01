#pragma once
#include <Arduino.h>
#include <SPI.h>

// RFM69CW Registeradressen
constexpr uint8_t REG_FIFO          = 0x00;
constexpr uint8_t REG_OPMODE        = 0x01;
constexpr uint8_t REG_DATAMODUL     = 0x02;
constexpr uint8_t REG_BITRATEMSB    = 0x03;
constexpr uint8_t REG_BITRATELSB    = 0x04;
constexpr uint8_t REG_FDEVMSB       = 0x05;
constexpr uint8_t REG_FDEVLSB       = 0x06;
constexpr uint8_t REG_FRFMSB        = 0x07;
constexpr uint8_t REG_FRFMID        = 0x08;
constexpr uint8_t REG_FRFLSB        = 0x09;
constexpr uint8_t REG_OCP           = 0x13;
constexpr uint8_t REG_LNA           = 0x18;
constexpr uint8_t REG_VERSION       = 0x10;
constexpr uint8_t REG_RXBW          = 0x19;
constexpr uint8_t REG_RSSIVALUE     = 0x24;
constexpr uint8_t REG_IRQFLAGS1     = 0x27;
constexpr uint8_t REG_IRQFLAGS2     = 0x28;
constexpr uint8_t REG_RSSITHRESH    = 0x29;
constexpr uint8_t REG_SYNCCONFIG    = 0x2E;
constexpr uint8_t REG_SYNCVALUE1    = 0x2F;
constexpr uint8_t REG_SYNCVALUE2    = 0x30;
constexpr uint8_t REG_SYNCVALUE3    = 0x31;
constexpr uint8_t REG_SYNCVALUE4    = 0x32;
constexpr uint8_t REG_SYNCVALUE5    = 0x33;
constexpr uint8_t REG_PACKETCONFIG1 = 0x37;
constexpr uint8_t REG_PAYLOADLENGTH = 0x38;
constexpr uint8_t REG_FIFOTHRESH    = 0x3C;
constexpr uint8_t REG_PACKETCONFIG2 = 0x3D;
constexpr uint8_t REG_TESTDAGC      = 0x6F;

// Betriebsmodi & IRQ-Flags
constexpr uint8_t OPMODE_STANDBY    = 0x04;
constexpr uint8_t OPMODE_RX         = 0x10;

constexpr uint8_t IRQ1_MODEREADY    = 0x80;
constexpr uint8_t IRQ2_FIFONOTEMPTY = 0x40;
constexpr uint8_t IRQ2_FIFOOVERRUN  = 0x10;

class Rfm69Radio {
private:
  uint8_t nssPin = 5;

public:
  void begin(uint8_t nss, uint8_t resetPin) {
    nssPin = nss;
    pinMode(nssPin, OUTPUT);
    digitalWrite(nssPin, HIGH);

    pinMode(resetPin, OUTPUT);
    digitalWrite(resetPin, HIGH);
    delay(10);
    digitalWrite(resetPin, LOW);
    delay(10);
  }

  uint8_t readReg(uint8_t addr) {
    digitalWrite(nssPin, LOW);
    SPI.transfer(addr & 0x7F);
    uint8_t val = SPI.transfer(0x00);
    digitalWrite(nssPin, HIGH);
    return val;
  }

  void writeReg(uint8_t addr, uint8_t val) {
    digitalWrite(nssPin, LOW);
    SPI.transfer(addr | 0x80);
    SPI.transfer(val);
    digitalWrite(nssPin, HIGH);
  }

  bool isDetected(uint8_t* versionOut = nullptr) {
    uint8_t firstVersion = readReg(REG_VERSION);
    delayMicroseconds(50);
    uint8_t version = readReg(REG_VERSION);
    if (versionOut) *versionOut = version;
    return firstVersion == 0x24 && version == 0x24;
  }

  int8_t readRssiDbm() {
    uint8_t raw = readReg(REG_RSSIVALUE);
    return -static_cast<int8_t>(raw >> 1);
  }

  bool enterStandbyAndFlush() {
    writeReg(REG_OPMODE, OPMODE_STANDBY);
    uint32_t start = millis();
    while ((readReg(REG_IRQFLAGS1) & IRQ1_MODEREADY) == 0) {
      if (millis() - start > 10) return false;
    }
    writeReg(REG_IRQFLAGS2, IRQ2_FIFOOVERRUN);
    while (readReg(REG_IRQFLAGS2) & IRQ2_FIFONOTEMPTY) {
      readReg(REG_FIFO);
    }
    return true;
  }

  bool enterRx() {
    writeReg(REG_OPMODE, OPMODE_RX);
    uint32_t start = millis();
    while ((readReg(REG_IRQFLAGS1) & IRQ1_MODEREADY) == 0) {
      if (millis() - start > 10) return false;
    }
    return true;
  }

  void applyLaCrosseProfile(uint8_t rxBwReg = 0x42) {
    if (!enterStandbyAndFlush()) return;
    writeReg(REG_DATAMODUL, 0x00);
    writeReg(REG_FRFMSB, 0xD9);
    writeReg(REG_FRFMID, 0x13);
    writeReg(REG_FRFLSB, 0x33);
    writeReg(REG_BITRATEMSB, 0x07);
    writeReg(REG_BITRATELSB, 0x40);
    writeReg(REG_FDEVMSB, 0x05);
    writeReg(REG_FDEVLSB, 0xC3);
    writeReg(REG_RXBW, rxBwReg);
    writeReg(REG_RSSITHRESH, 0xDC);
    writeReg(REG_SYNCCONFIG, 0x88);
    writeReg(REG_SYNCVALUE1, 0x2D);
    writeReg(REG_SYNCVALUE2, 0xD4);
    writeReg(REG_PACKETCONFIG1, 0x00);
    writeReg(REG_PAYLOADLENGTH, 5);
    writeReg(REG_FIFOTHRESH, 0x84);
    writeReg(REG_PACKETCONFIG2, 0x02);
    enterRx();
  }

  void applyEC3000Profile() {
    if (!enterStandbyAndFlush()) return;
    writeReg(REG_DATAMODUL, 0x00);

    // Frequenz: 868.300 MHz
    writeReg(REG_FRFMSB, 0xD9);
    writeReg(REG_FRFMID, 0x13);
    writeReg(REG_FRFLSB, 0x33);

    // Bitrate: 20.000 kbps
    writeReg(REG_BITRATEMSB, 0x06);
    writeReg(REG_BITRATELSB, 0x40);

    // Frequenzhub: 20 kHz
    writeReg(REG_FDEVMSB, 0x01);
    writeReg(REG_FDEVLSB, 0x48);

    // EC3000 receiver settings
    writeReg(REG_OCP, 0x0F);
    writeReg(REG_LNA, 0x80);
    writeReg(REG_RXBW, 0x42);
    writeReg(REG_RSSITHRESH, 0xDC);

    // Five-byte EC3000 sync word
    writeReg(REG_SYNCCONFIG, 0xA0);
    writeReg(REG_SYNCVALUE1, 0x13);
    writeReg(REG_SYNCVALUE2, 0xF1);
    writeReg(REG_SYNCVALUE3, 0x85);
    writeReg(REG_SYNCVALUE4, 0xD3);
    writeReg(REG_SYNCVALUE5, 0xAC);

    // Collect one complete fixed-length receive block for software decoding
    writeReg(REG_PACKETCONFIG1, 0x08);
    writeReg(REG_PAYLOADLENGTH, 64);
    writeReg(REG_FIFOTHRESH, 0x8F);
    writeReg(REG_PACKETCONFIG2, 0x12);
    writeReg(REG_TESTDAGC, 0x30);
    enterRx();
  }
};
