/**
 * @file config_lights.h
 * @brief Constants of board 2 (lights and entrance): pins, PIR and Shadow keys.
 *
 * Board: ESP32-DevKitC (38 pins). The five zone lights are added with
 * ZoneLight (step D3); their pins are already fixed here.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config_common.h"

namespace config {

/** Identity of this board inside the smart home. */
namespace board {
constexpr char THING_SUFFIX[] = "-lights";  // Thing: smartloft-<LINK_CODE>-lights
}  // namespace board

/** ESP32 GPIO numbers. */
namespace pins {
// Yellow LED + 220 ohm per zone, all on side B (position counted from the antenna).
constexpr uint8_t LIGHT_KITCHEN = 23;   // Side B, pos. 2: kitchen (right wall)
constexpr uint8_t LIGHT_BEDROOM = 22;   // Side B, pos. 3: bedroom (left wall, bed)
constexpr uint8_t LIGHT_LIVING = 21;    // Side B, pos. 6: living room (left wall, sofa)
constexpr uint8_t LIGHT_BATHROOM = 19;  // Side B, pos. 8: bathroom (right wall)
constexpr uint8_t LIGHT_DESK = 18;      // Side B, pos. 9: desk (left wall)
constexpr uint8_t PIR_OUTPUT = 26;      // AM312 digital output (3.3 V, active HIGH)
constexpr uint8_t PRESENCE_LED = 32;    // Presence LED + 220 ohm (side A, pos. 7, at the door)
constexpr int STATUS_LED = 33;          // Connection LED, optional: not wired on the model
}  // namespace pins

/** Shadow document contract of the -lights Thing. */
namespace shadow_doc {
constexpr char KEY_PRESENCE[] = "presence";  // reported: boolean
// One flat attribute per zone, desired and reported, value LIGHT_ON/LIGHT_OFF.
constexpr char KEY_LIGHT_KITCHEN[] = "light_kitchen";
constexpr char KEY_LIGHT_LIVING[] = "light_living";
constexpr char KEY_LIGHT_BATHROOM[] = "light_bathroom";
constexpr char KEY_LIGHT_DESK[] = "light_desk";
constexpr char KEY_LIGHT_BEDROOM[] = "light_bedroom";
constexpr char LIGHT_ON[] = "on";    // Valid value of every KEY_LIGHT_*
constexpr char LIGHT_OFF[] = "off";  // Valid value of every KEY_LIGHT_*
// desired (rename command, cleared once applied) and reported (all five):
// {"light_kitchen": "cocina", ...}. The keys never change; only the names do.
constexpr char KEY_LIGHT_NAMES[] = "light_names";
}  // namespace shadow_doc

/** Zone names used in the logs (zone=... in LIGHT_APPLIED). */
namespace zones {
constexpr char KITCHEN[] = "kitchen";
constexpr char LIVING[] = "living";
constexpr char BATHROOM[] = "bathroom";
constexpr char BEDROOM[] = "bedroom";
constexpr char DESK[] = "desk";
}  // namespace zones

/** White LEDs that represent the zone lights (220 ohm, active HIGH). */
namespace light {
constexpr bool ACTIVE_HIGH = true;  // GPIO HIGH turns the LED on
}  // namespace light

/**
 * Events of the -lights Thing and their report priority (higher wins when
 * two events fall inside the minimum report interval).
 */
namespace lights_events {
constexpr char LIGHT_CHANGED[] = "light_changed";
constexpr char PRESENCE_DETECTED[] = "presence_detected";  // Rising edge of presence
constexpr char PRESENCE_CLEARED[] = "presence_cleared";    // Falling edge of presence
constexpr char LIGHT_NAMES_CHANGED[] = "light_names_changed";  // A light was renamed

constexpr uint8_t PRIORITY_LIGHT = 30;              // light_changed
constexpr uint8_t PRIORITY_LIGHT_NAMES = 25;        // light_names_changed
constexpr uint8_t PRIORITY_PRESENCE_DETECTED = 20;  // presence_detected
constexpr uint8_t PRIORITY_PRESENCE_CLEARED = 10;   // presence_cleared
}  // namespace lights_events

/**
 * Names of the zone lights, chosen by the user from Alexa (F1). Each light is
 * identified by its Shadow key; its name is configurable data kept in NVS,
 * so a rename does not touch the stored history or the rules.
 */
namespace light_names {
constexpr size_t ZONE_COUNT = 5;  // Zone lights of board 2
// Same order in both arrays.
constexpr const char* KEYS[ZONE_COUNT] = {
    shadow_doc::KEY_LIGHT_KITCHEN, shadow_doc::KEY_LIGHT_BEDROOM,
    shadow_doc::KEY_LIGHT_LIVING, shadow_doc::KEY_LIGHT_BATHROOM,
    shadow_doc::KEY_LIGHT_DESK};
constexpr const char* DEFAULTS[ZONE_COUNT] = {
    "cocina", "habitación", "sala", "baño", "escritorio"};
constexpr size_t MIN_CHARS = 2;           // Shortest name [characters]
constexpr size_t MAX_CHARS = 20;          // Longest name [characters]
constexpr char RESERVED_NAME[] = "todas"; // Means every light in the skill
constexpr char NVS_NAMESPACE[] = "light_names";  // Keys: the Shadow keys (<= 15 chars)
}  // namespace light_names

/** LED that shows a person at the entrance (F6). */
namespace presence_led {
constexpr bool ACTIVE_HIGH = true;  // GPIO HIGH turns the LED on
}  // namespace presence_led

/** AM312 PIR presence sensor. */
namespace pir {
constexpr uint32_t POLL_PERIOD_MS = 50;       // Between digital reads [ms]
constexpr uint32_t WARMUP_MS = 30000;         // Output ignored after boot [ms]
constexpr uint32_t PRESENCE_HOLD_MS = 10000;  // Presence kept after last motion [ms]
}  // namespace pir

}  // namespace config
