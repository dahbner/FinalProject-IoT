/**
 * @file LightNames.h
 * @brief Configurable names of the five zone lights (F1).
 */
#pragma once

#include <Arduino.h>

#include "DeviceComponent.h"
#include "LightNameStore.h"
#include "config_lights.h"

/**
 * @brief Owns the name of every zone light, validated and kept in NVS.
 *
 * The skill renames a light by writing desired.light_names, a map from the
 * light's Shadow key to its new name ({"light_living": "salón"}); it may
 * hold one zone or several. The board applies the whole command or none of
 * it, saves the names in NVS, reports all five in reported.light_names and
 * clears the command. The light keys and pins never change.
 *
 * Validation (also done by the skill, repeated here so a hand-written
 * desired cannot skip it): every key is a light key; every name, once
 * trimmed, has MIN_CHARS to MAX_CHARS characters of letters, digits, spaces
 * or hyphens; no name is "todas"; and the five names stay different. Names
 * are compared without case or accents ("Baño" equals "bano").
 */
class LightNames : public DeviceComponent {
 public:
  /** Loads the stored names, or keeps the defaults. */
  void begin() override;

  /** Nothing to do over time: names change only on commands. */
  void update(uint32_t nowMs) override;

  /** Adds "light_names": {key: name} for the five lights. */
  void fillReported(JsonObject reported) const override;

  /** Validates and applies desired.light_names, when present. */
  void applyDesired(JsonObjectConst desired, DesiredSource source) override;

  /**
   * Comparison form of a name: lower case, without accents or diaeresis
   * (ñ is kept), single spaces.
   */
  static String normalized(const String& name);

 private:
  void reject(const char* reason, const char* detail);
  static int indexOfKey(const char* key);
  static String tidy(const char* raw);
  static const char* checkName(const String& name);

  String names_[config::light_names::ZONE_COUNT];
  LightNameStore store_;
};
