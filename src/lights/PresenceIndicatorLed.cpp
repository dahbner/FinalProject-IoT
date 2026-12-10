/**
 * @file PresenceIndicatorLed.cpp
 * @brief Presence LED output.
 */
#include "PresenceIndicatorLed.h"

#include <Arduino.h>

#include "EventLog.h"
#include "config_lights.h"

PresenceIndicatorLed::PresenceIndicatorLed(const PresenceSensor& presence)
    : presence_(presence) {}

void PresenceIndicatorLed::begin() {
  pinMode(config::pins::PRESENCE_LED, OUTPUT);
  write(false);
}

void PresenceIndicatorLed::update(uint32_t nowMs) {
  (void)nowMs;
  const bool present = presence_.isPresent();
  if (present != on_) {
    write(present);
    EventLog::record(on_ ? "PRESENCE_LED_ON" : "PRESENCE_LED_OFF");
  }
}

void PresenceIndicatorLed::fillReported(JsonObject reported) const {
  (void)reported;
}

void PresenceIndicatorLed::write(bool on) {
  on_ = on;
  const bool level = on_ == config::presence_led::ACTIVE_HIGH;
  digitalWrite(config::pins::PRESENCE_LED, level ? HIGH : LOW);
}
