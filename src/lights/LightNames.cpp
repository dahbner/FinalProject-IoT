/**
 * @file LightNames.cpp
 * @brief Light names: validation, NVS and the light_names_changed event.
 */
#include "LightNames.h"

#include <ctype.h>
#include <string.h>

#include "EventLog.h"

namespace names_cfg = config::light_names;
namespace doc = config::shadow_doc;

namespace {
// Second byte of the two-byte UTF-8 letters accepted besides ASCII (lead
// byte 0xC3), with the ASCII letter each one is compared as. 'n' marks the
// ñ, which is kept as it is, because "año" and "ano" are different words.
struct AccentedLetter {
  uint8_t second;
  char plain;
};
constexpr uint8_t UTF8_LEAD_LATIN1 = 0xC3;
constexpr AccentedLetter ACCENTED[] = {
    {0xA1, 'a'}, {0x81, 'a'},  // á Á
    {0xA9, 'e'}, {0x89, 'e'},  // é É
    {0xAD, 'i'}, {0x8D, 'i'},  // í Í
    {0xB3, 'o'}, {0x93, 'o'},  // ó Ó
    {0xBA, 'u'}, {0x9A, 'u'},  // ú Ú
    {0xBC, 'u'}, {0x9C, 'u'},  // ü Ü
    {0xB1, 'n'}, {0x91, 'n'},  // ñ Ñ
};
constexpr uint8_t SMALL_ENYE_SECOND = 0xB1;  // ñ = C3 B1

const AccentedLetter* findAccented(uint8_t second) {
  for (const AccentedLetter& letter : ACCENTED) {
    if (letter.second == second) {
      return &letter;
    }
  }
  return nullptr;
}
}  // namespace

void LightNames::begin() {
  for (size_t i = 0; i < names_cfg::ZONE_COUNT; ++i) {
    names_[i] = names_cfg::DEFAULTS[i];
  }
  store_.load(names_);
}

void LightNames::update(uint32_t nowMs) {
  (void)nowMs;
}

void LightNames::fillReported(JsonObject reported) const {
  JsonObject names = reported[doc::KEY_LIGHT_NAMES].to<JsonObject>();
  for (size_t i = 0; i < names_cfg::ZONE_COUNT; ++i) {
    names[names_cfg::KEYS[i]] = names_[i];
  }
}

void LightNames::applyDesired(JsonObjectConst desired, DesiredSource source) {
  JsonVariantConst value = desired[doc::KEY_LIGHT_NAMES];
  if (value.isNull()) {
    return;  // This command is for another component.
  }
  // Applied or rejected, the command is cleared so it is not repeated.
  markDesiredConsumed(doc::KEY_LIGHT_NAMES);
  markDesiredConsumed(config::report_doc::KEY_CMD_ORIGIN);

  if (!value.is<JsonObjectConst>()) {
    reject("not_an_object", "");
    return;
  }

  String proposed[names_cfg::ZONE_COUNT];
  for (size_t i = 0; i < names_cfg::ZONE_COUNT; ++i) {
    proposed[i] = names_[i];
  }
  for (JsonPairConst entry : value.as<JsonObjectConst>()) {
    const int index = indexOfKey(entry.key().c_str());
    if (index < 0) {
      reject("unknown_light", entry.key().c_str());
      return;
    }
    const char* raw = entry.value().as<const char*>();
    if (raw == nullptr) {
      reject("not_a_string", entry.key().c_str());
      return;
    }
    const String name = tidy(raw);
    const char* problem = checkName(name);
    if (problem != nullptr) {
      reject(problem, entry.key().c_str());
      return;
    }
    proposed[index] = name;
  }

  for (size_t i = 0; i < names_cfg::ZONE_COUNT; ++i) {
    for (size_t j = i + 1; j < names_cfg::ZONE_COUNT; ++j) {
      if (normalized(proposed[i]) == normalized(proposed[j])) {
        reject("duplicate_name", names_cfg::KEYS[j]);
        return;
      }
    }
  }

  String changes;
  for (size_t i = 0; i < names_cfg::ZONE_COUNT; ++i) {
    if (proposed[i] != names_[i]) {
      changes += String(changes.isEmpty() ? "" : " ") + names_cfg::KEYS[i] +
                 "=" + proposed[i];
      names_[i] = proposed[i];
    }
  }
  if (changes.isEmpty()) {
    requestConfirmation();  // Same names; the report clears the delta.
    return;
  }

  const char* origin = commandOrigin(desired, source);
  store_.save(names_);
  EventLog::recordf("LIGHT_NAMES_APPLIED", "%s origin=%s", changes.c_str(), origin);
  requestReport(config::lights_events::LIGHT_NAMES_CHANGED,
                config::lights_events::PRIORITY_LIGHT_NAMES, origin);
}

String LightNames::normalized(const String& name) {
  String plain;
  const size_t length = name.length();
  for (size_t i = 0; i < length; ++i) {
    const uint8_t byte = static_cast<uint8_t>(name[i]);
    if (byte == UTF8_LEAD_LATIN1 && i + 1 < length) {
      const AccentedLetter* letter =
          findAccented(static_cast<uint8_t>(name[i + 1]));
      if (letter != nullptr) {
        if (letter->plain == 'n') {
          plain += static_cast<char>(UTF8_LEAD_LATIN1);  // Keep ñ (lower case).
          plain += static_cast<char>(SMALL_ENYE_SECOND);
        } else {
          plain += letter->plain;
        }
        ++i;
        continue;
      }
    }
    if (byte == ' ' && (plain.isEmpty() || plain.endsWith(" "))) {
      continue;  // Single spaces, none at the start.
    }
    plain += static_cast<char>(tolower(byte));
  }
  plain.trim();
  return plain;
}

void LightNames::reject(const char* reason, const char* detail) {
  EventLog::recordf("COMMAND_REJECTED", "reason=%s key=%s light=%s", reason,
                    doc::KEY_LIGHT_NAMES, detail);
  requestConfirmation();  // Reports the unchanged names; clears the delta.
}

int LightNames::indexOfKey(const char* key) {
  for (size_t i = 0; i < names_cfg::ZONE_COUNT; ++i) {
    if (strcmp(key, names_cfg::KEYS[i]) == 0) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

String LightNames::tidy(const char* raw) {
  String name;
  for (const char* c = raw; *c != '\0'; ++c) {
    if (*c == ' ' && (name.isEmpty() || name.endsWith(" "))) {
      continue;  // Collapses repeated spaces and drops leading ones.
    }
    name += *c;
  }
  name.trim();
  return name;
}

const char* LightNames::checkName(const String& name) {
  size_t characters = 0;
  const size_t length = name.length();
  for (size_t i = 0; i < length; ++i) {
    const uint8_t byte = static_cast<uint8_t>(name[i]);
    if (byte == UTF8_LEAD_LATIN1 && i + 1 < length &&
        findAccented(static_cast<uint8_t>(name[i + 1])) != nullptr) {
      ++i;  // Accepted two-byte letter.
    } else if (!(isalnum(byte) || byte == ' ' || byte == '-')) {
      return "bad_characters";
    }
    ++characters;
  }
  if (characters < names_cfg::MIN_CHARS || characters > names_cfg::MAX_CHARS) {
    return "bad_length";
  }
  if (normalized(name) == names_cfg::RESERVED_NAME) {
    return "reserved_name";
  }
  return nullptr;
}
