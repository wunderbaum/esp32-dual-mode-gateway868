#pragma once
#include <Arduino.h>
#include <functional>

enum class RadioMode {
  LACROSSE,
  EC3000
};

struct DualRadioScheduler {
  RadioMode mode = RadioMode::EC3000;
  uint32_t modeStartMs = 0;

  uint32_t maxLaCrosseWindowMs = DEFAULT_LACROSSE_WINDOW_MS;
  uint32_t ec3000WindowMs = DEFAULT_EC3000_WINDOW_MS;

  uint32_t lockUntilMs = 0;
  uint32_t expectedLaCrosseMask = 0;
  uint32_t receivedLaCrosseMask = 0;

  uint64_t totalLaCrosseMs = 0;
  uint64_t totalEC3000Ms = 0;
  uint32_t earlySwitchCount = 0;
  uint32_t timeoutSwitchCount = 0;

  std::function<void(RadioMode)> onModeChangeCallback;

  bool isLocked() const {
    return lockUntilMs != 0 && (int32_t)(lockUntilMs - millis()) > 0;
  }

  void recordElapsedTime() {
    uint32_t now = millis();
    uint32_t delta = now - modeStartMs;
    if (mode == RadioMode::LACROSSE) totalLaCrosseMs += delta;
    else totalEC3000Ms += delta;
    modeStartMs = now;
  }

  void switchToLaCrosse(uint32_t activeSensorMask) {
    recordElapsedTime();
    mode = RadioMode::LACROSSE;
    expectedLaCrosseMask = activeSensorMask;
    receivedLaCrosseMask = 0;
    if (onModeChangeCallback) onModeChangeCallback(RadioMode::LACROSSE);
  }

  void switchToEC3000(bool wasEarlySwitch = false) {
    if (isLocked()) return;
    recordElapsedTime();
    if (mode == RadioMode::LACROSSE) {
      if (wasEarlySwitch) earlySwitchCount++;
      else timeoutSwitchCount++;
    }
    mode = RadioMode::EC3000;
    if (onModeChangeCallback) onModeChangeCallback(RadioMode::EC3000);
  }

  void lockLaCrosseForDiscovery(uint32_t durationMs = DEFAULT_DISCOVERY_LOCK_MS) {
    lockUntilMs = millis() + durationMs;
    switchToLaCrosse(0);
  }

  void releaseLockAndResume() {
    lockUntilMs = 0;
    switchToEC3000(false);
  }

  void notifyLaCrosseSensorReceived(uint8_t sensorIndex) {
    if (mode != RadioMode::LACROSSE || sensorIndex >= 32 || isLocked()) return;
    receivedLaCrosseMask |= (1UL << sensorIndex);
    if (expectedLaCrosseMask != 0 &&
        (receivedLaCrosseMask & expectedLaCrosseMask) == expectedLaCrosseMask) {
      switchToEC3000(true);
    }
  }

  void tick(uint32_t currentActiveSensorMask) {
    if (isLocked()) {
      if (mode != RadioMode::LACROSSE) switchToLaCrosse(0);
      return;
    }
    if (lockUntilMs != 0) {
      lockUntilMs = 0;
      switchToEC3000(false);
      return;
    }

    uint32_t elapsed = millis() - modeStartMs;
    if (mode == RadioMode::LACROSSE && elapsed >= maxLaCrosseWindowMs) {
      switchToEC3000(false);
    } else if (mode == RadioMode::EC3000 && elapsed >= ec3000WindowMs) {
      switchToLaCrosse(currentActiveSensorMask);
    }
  }
};
