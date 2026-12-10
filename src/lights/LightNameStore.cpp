/**
 * @file LightNameStore.cpp
 * @brief NVS read and write of the light names.
 */
#include "LightNameStore.h"

#include "EventLog.h"

namespace names_cfg = config::light_names;

namespace {
constexpr bool READ_ONLY = true;
constexpr bool READ_WRITE = false;
}  // namespace

bool LightNameStore::load(String (&names)[names_cfg::ZONE_COUNT]) {
  if (!preferences_.begin(names_cfg::NVS_NAMESPACE, READ_ONLY)) {
    EventLog::record("LIGHT_NAMES_DEFAULTS reason=empty_nvs");
    return false;  // The namespace does not exist yet: first boot.
  }
  size_t found = 0;
  for (size_t i = 0; i < names_cfg::ZONE_COUNT; ++i) {
    if (preferences_.isKey(names_cfg::KEYS[i])) {
      names[i] = preferences_.getString(names_cfg::KEYS[i], names[i]);
      ++found;
    }
  }
  preferences_.end();
  EventLog::recordf("LIGHT_NAMES_LOADED", "stored=%u", static_cast<unsigned>(found));
  return found > 0;
}

void LightNameStore::save(const String (&names)[names_cfg::ZONE_COUNT]) {
  if (!preferences_.begin(names_cfg::NVS_NAMESPACE, READ_WRITE)) {
    EventLog::record("LIGHT_NAMES_SAVE_FAILED");
    return;
  }
  for (size_t i = 0; i < names_cfg::ZONE_COUNT; ++i) {
    const char* key = names_cfg::KEYS[i];
    // Skipped when the same name is already stored (no flash write).
    if (!preferences_.isKey(key) || preferences_.getString(key) != names[i]) {
      preferences_.putString(key, names[i]);
    }
  }
  preferences_.end();
  EventLog::record("LIGHT_NAMES_SAVED");
}
