/**
 * @file GasIndicatorLed.cpp
 * @brief Gas LED that blinks with the alarm buzzer.
 */
#include "GasIndicatorLed.h"

#include <Arduino.h>

#include "config_vent.h"

GasIndicatorLed::GasIndicatorLed(const AlarmBuzzer& buzzer) : buzzer_(buzzer) {}

void GasIndicatorLed::begin() {
  pinMode(config::pins::GAS_LED, OUTPUT);
  write(false);
}

void GasIndicatorLed::update(uint32_t nowMs) {
  (void)nowMs;  // The buzzer keeps the time of the pattern.
  const bool wanted = buzzer_.isSounding();  // Only during an alarm in auto
  if (wanted != on_) {
    write(wanted);
  }
}

void GasIndicatorLed::fillReported(JsonObject reported) const {
  (void)reported;
}

void GasIndicatorLed::write(bool on) {
  on_ = on;
  digitalWrite(config::pins::GAS_LED, on_ ? HIGH : LOW);
}
