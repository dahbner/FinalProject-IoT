/**
 * @file GasIndicatorLed.h
 * @brief LED on D32 that shows the gas alarm of board 1 together with the buzzer.
 */
#pragma once

#include <stdint.h>

#include "AlarmBuzzer.h"
#include "DeviceComponent.h"

/**
 * @brief Blinks with the buzzer during a gas alarm in auto mode; off otherwise.
 *
 * It does not keep its own clock: it copies the buzzer's phase, so light and
 * sound start and stop together (2 s on, 2 s off). In manual mode, while the
 * sensor warms up and with normal air the buzzer is silent, so the LED stays
 * off. It works without Internet. It is an indicator, not an actuator: it
 * reports nothing.
 */
class GasIndicatorLed : public DeviceComponent {
 public:
  explicit GasIndicatorLed(const AlarmBuzzer& buzzer);

  /** Configures the pin, LED off. */
  void begin() override;

  /** Follows the buzzer without blocking. */
  void update(uint32_t nowMs) override;

  /** The LED is not part of the Shadow document. */
  void fillReported(JsonObject reported) const override;

 private:
  void write(bool on);

  const AlarmBuzzer& buzzer_;
  bool on_ = false;
};
