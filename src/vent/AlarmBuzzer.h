/**
 * @file AlarmBuzzer.h
 * @brief Active buzzer on D25 that sounds during a gas alarm in auto mode (F4).
 */
#pragma once

#include <stdint.h>

#include "DeviceComponent.h"
#include "VentilationController.h"

/**
 * @brief Sounds an intermittent pattern while VentilationController says so.
 *
 * The controller decides (gas alarm on and mode auto); this class only
 * produces the pattern (ON_MS sounding, OFF_MS silent) without blocking and
 * reports "buzzer": "on"/"off". It follows a mode change at once, also one
 * made by C1, and it works without Internet: it is edge logic. During the
 * sensor warm-up there is no alarm, so it is silent.
 */
class AlarmBuzzer : public DeviceComponent {
 public:
  explicit AlarmBuzzer(const VentilationController& ventilation);

  /** Configures the signal (silent) and then powers the module. */
  void begin() override;

  /** Starts, keeps or stops the pattern. */
  void update(uint32_t nowMs) override;

  /** Adds "buzzer": "on" while the alarm sounds, else "off". */
  void fillReported(JsonObject reported) const override;

  /** True during the sounding half of the pattern; the gas LED follows it. */
  bool isSounding() const { return active_ && sounding_; }

 private:
  void write(bool sounding);

  const VentilationController& ventilation_;
  bool active_ = false;    // Alarm pattern running
  bool sounding_ = false;  // Current half of the pattern
  uint32_t phaseStartMs_ = 0;
};
