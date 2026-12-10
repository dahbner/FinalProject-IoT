/**
 * @file PresenceIndicatorLed.h
 * @brief LED on GPIO33 that is on while someone is at the entrance (F6).
 */
#pragma once

#include <stdint.h>

#include "DeviceComponent.h"
#include "PresenceSensor.h"

/**
 * @brief Follows the presence state computed by PresenceSensor.
 *
 * On with presence_detected, off with presence_cleared (PRESENCE_HOLD_MS
 * after the last movement) and off during the PIR warm-up. It is local
 * logic: it works without Internet and does not depend on Alexa. It is an
 * indicator, separate from the connection LED, so each LED shows one thing;
 * it reports nothing to the Shadow (presence is already reported).
 */
class PresenceIndicatorLed : public DeviceComponent {
 public:
  explicit PresenceIndicatorLed(const PresenceSensor& presence);

  /** Configures the pin, LED off. */
  void begin() override;

  /** Turns the LED on or off when the presence state changes. */
  void update(uint32_t nowMs) override;

  /** The LED is not part of the Shadow document. */
  void fillReported(JsonObject reported) const override;

 private:
  void write(bool on);

  const PresenceSensor& presence_;
  bool on_ = false;
};
