/**
 * @file AlarmBuzzer.cpp
 * @brief Buzzer pattern and its Shadow attribute.
 */
#include "AlarmBuzzer.h"

#include <Arduino.h>
#include <driver/gpio.h>

#include "EventLog.h"
#include "config_vent.h"

AlarmBuzzer::AlarmBuzzer(const VentilationController& ventilation)
    : ventilation_(ventilation) {}

void AlarmBuzzer::begin() {
  // Silent level first, then power: the module never sees a sounding level.
  pinMode(config::pins::BUZZER, OUTPUT);
  write(false);
  pinMode(config::pins::BUZZER_POWER, OUTPUT);
  gpio_set_drive_capability(static_cast<gpio_num_t>(config::pins::BUZZER_POWER),
                            GPIO_DRIVE_CAP_3);  // Strongest drive for the module
  digitalWrite(config::pins::BUZZER_POWER, HIGH);
}

void AlarmBuzzer::update(uint32_t nowMs) {
  const bool wanted = ventilation_.buzzerShouldSound();
  if (wanted != active_) {
    active_ = wanted;
    phaseStartMs_ = nowMs;
    write(active_);  // The pattern starts with its sounding half.
    EventLog::record(active_ ? "BUZZER_ON" : "BUZZER_OFF");
    return;
  }
  if (!active_) {
    return;
  }
  const uint32_t phaseMs = sounding_ ? config::buzzer::ON_MS : config::buzzer::OFF_MS;
  if (nowMs - phaseStartMs_ >= phaseMs) {
    phaseStartMs_ = nowMs;
    write(!sounding_);
  }
}

void AlarmBuzzer::fillReported(JsonObject reported) const {
  namespace doc = config::shadow_doc;
  reported[doc::KEY_BUZZER] = active_ ? doc::BUZZER_ON : doc::BUZZER_OFF;
}

void AlarmBuzzer::write(bool sounding) {
  sounding_ = sounding;
  const bool level = sounding_ == config::buzzer::ACTIVE_HIGH;
  digitalWrite(config::pins::BUZZER, level ? HIGH : LOW);
}
