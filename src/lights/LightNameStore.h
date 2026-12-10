/**
 * @file LightNameStore.h
 * @brief Keeps the names of the zone lights in the ESP32 NVS.
 */
#pragma once

#include <Arduino.h>
#include <Preferences.h>

#include "config_lights.h"

/**
 * @brief Loads and saves the five light names with Preferences.
 *
 * A rename survives a restart, also without Internet. Each name is written
 * only when it changed, to avoid wearing the flash.
 */
class LightNameStore {
 public:
  /**
   * Reads the stored names. A zone without a stored name keeps the value it
   * already has in names (the default).
   * @return true when at least one stored name was found.
   */
  bool load(String (&names)[config::light_names::ZONE_COUNT]);

  /** Writes the names that differ from the stored ones. */
  void save(const String (&names)[config::light_names::ZONE_COUNT]);

 private:
  Preferences preferences_;
};
