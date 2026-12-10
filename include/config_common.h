/**
 * @file config_common.h
 * @brief Constants shared by both SmartLoft firmwares: identity, logging,
 * network, clock, health, Shadow API, reporting and status LED.
 *
 * Board-specific constants live in config_vent.h and config_lights.h.
 * Credentials and the AWS endpoint live in secrets_<board>.h, which are not
 * committed.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <time.h>

namespace config {

/** Identity of the smart home in AWS IoT Core. */
namespace device {
// Thing name = THING_NAME_PREFIX + LINK_CODE + board suffix ("-vent"/"-lights").
constexpr char THING_NAME_PREFIX[] = "smartloft-";
constexpr uint32_t LINK_CODE = 739264;  // Six digits, first digit not 0; spoken to Alexa
}  // namespace device

/** Serial event log. */
namespace serial_log {
constexpr uint32_t BAUD_RATE = 115200;        // Serial Monitor speed [baud]
constexpr uint16_t MAX_DETAILS_LENGTH = 1280;  // Longest formatted detail [characters]
}  // namespace serial_log

/** WiFi, TLS and MQTT connection settings. */
namespace network {
constexpr uint32_t WIFI_RETRY_INTERVAL_MS = 10000;  // Between attempts to the saved network [ms]
// Backoff after failed MQTT attempts: the first retry waits
// MQTT_RETRY_INTERVAL_MS, each further failure doubles it up to
// MQTT_RETRY_MAX_INTERVAL_MS, so a board without Internet spends a smaller
// share of its loop blocked in connection attempts (D-08).
constexpr uint32_t MQTT_RETRY_INTERVAL_MS = 5000;       // First retry after a failure [ms]
constexpr uint32_t MQTT_RETRY_MAX_INTERVAL_MS = 30000;  // Longest wait between attempts [ms]
// The endpoint IP is resolved once and reused, so an attempt without Internet
// does not wait for the DNS (up to 14 s in lwIP). It is resolved again after
// this many failed attempts in a row with the cached IP.
constexpr uint8_t DNS_REFRESH_AFTER_FAILURES = 5;
constexpr uint16_t MQTT_PORT = 8883;                // MQTT over TLS port
// The /get/accepted reply carries desired, reported, delta and the metadata of
// every key; for board 1 it passed 2048 bytes and PubSubClient dropped it
// without notice (no GET_RX, PF-A02).
constexpr uint16_t MQTT_BUFFER_SIZE = 4096;         // Largest MQTT packet [bytes]
constexpr uint16_t MQTT_KEEPALIVE_S = 60;           // MQTT keep-alive [s]
// 10 s instead of 5 s: more margin for the CONNACK on a slow link. It did not
// fix the drops at -75 dBm (Informe_P4, defect D-07); a stronger signal did.
constexpr uint16_t MQTT_SOCKET_TIMEOUT_S = 10;      // MQTT read timeout [s]
// TCP connect limit. Without Internet the attempt waits all of it; with
// Internet the connection to AWS takes well under 1 s. Was 8 s (D-08).
constexpr uint32_t TLS_CONNECT_TIMEOUT_S = 3;       // TCP connect limit [s]
constexpr uint32_t TLS_HANDSHAKE_TIMEOUT_S = 8;     // TLS handshake limit [s]
constexpr uint8_t MQTT_SUBSCRIBE_QOS = 1;           // QoS of Shadow subscriptions
constexpr uint32_t GET_AFTER_SUBSCRIBE_MS = 500;    // Wait for subscriptions before /get [ms]
constexpr uint32_t GET_RESPONSE_TIMEOUT_MS = 5000;  // Repeat /get after this silence [ms]
}  // namespace network

/**
 * Captive portal (WiFiManager) to choose the WiFi network (RF16). The access
 * point is named like the Thing (smartloft-<code>-vent / -lights); its
 * password is PORTAL_PASSWORD in secrets_<board>.h.
 */
namespace portal {
constexpr uint8_t BUTTON_PIN = 0;          // BOOT button of both boards (pressed = LOW)
constexpr uint32_t BUTTON_HOLD_MS = 3000;  // Hold time that reopens the portal [ms]
constexpr uint32_t TIMEOUT_S = 180;        // Portal closes after this time without saving [s]
constexpr uint32_t CONNECT_TIMEOUT_S = 10; // Limit of each WiFiManager connection attempt [s]
// Without the saved network for this long, the portal opens again.
constexpr uint32_t REOPEN_AFTER_DISCONNECT_MS = 120000;  // [ms]
}  // namespace portal

/** UTC clock used for device_ts and to correlate logs with CloudWatch. */
namespace clock_sync {
constexpr char NTP_SERVER_PRIMARY[] = "pool.ntp.org";
constexpr char NTP_SERVER_SECONDARY[] = "time.google.com";
constexpr long UTC_OFFSET_S = 0;  // Logs use UTC, like CloudWatch
constexpr long DST_OFFSET_S = 0;  // No daylight saving time in UTC
constexpr time_t MIN_VALID_EPOCH_S = 1767225600;  // 2026-01-01: clock is set
}  // namespace clock_sync

/** Stability evidence: health log and loop watchdog. */
namespace health {
constexpr uint32_t LOG_PERIOD_MS = 60000;  // Between HEALTH lines [ms]
// Longest legal blocking call: the DNS lookup runs alone (lwIP limit 14 s);
// the connection is a separate call: TCP 3 s + TLS 8 s + MQTT 10 s = 21 s.
constexpr uint32_t WATCHDOG_TIMEOUT_S = 30;  // Reset if loop() stalls [s]
}  // namespace health

/** Device Shadow topics and error codes. */
namespace shadow_api {
constexpr char TOPIC_PREFIX[] = "$aws/things/";  // Topic = prefix + thing + suffix
constexpr char TOPIC_UPDATE[] = "/shadow/update";
constexpr char TOPIC_UPDATE_DELTA[] = "/shadow/update/delta";
constexpr char TOPIC_UPDATE_REJECTED[] = "/shadow/update/rejected";
constexpr char TOPIC_GET[] = "/shadow/get";
constexpr char TOPIC_GET_ACCEPTED[] = "/shadow/get/accepted";
constexpr char TOPIC_GET_REJECTED[] = "/shadow/get/rejected";
constexpr int ERROR_CODE_NOT_FOUND = 404;  // /get rejected: Shadow does not exist yet
constexpr char KEY_VERSION[] = "version";  // Shadow document version
}  // namespace shadow_api

/** Shadow reporting policy. */
namespace report {
constexpr uint32_t HEARTBEAT_PERIOD_MS = 60000;    // Max time between reports [ms]
constexpr uint32_t MIN_REPORT_INTERVAL_MS = 1000;  // Min time between reports [ms]
// Full vent report plus "desired": {key: null} is about 400 bytes (contract V3).
constexpr uint16_t PAYLOAD_BUFFER_SIZE = 1024;     // Serialized report limit [bytes]
}  // namespace report

/**
 * Report metadata shared by both Things. Board-specific events and their
 * priorities live in config_vent.h and config_lights.h.
 */
namespace report_doc {
constexpr char KEY_EVENT[] = "event";            // reported: why this report was sent
constexpr char KEY_ORIGIN[] = "origin";          // reported: who caused the last change
constexpr char KEY_SEQ[] = "seq";                // reported: report counter since boot
constexpr char KEY_DEVICE_TS[] = "device_ts";    // reported: UTC epoch at publish [ms]
constexpr char KEY_CMD_ORIGIN[] = "cmd_origin";  // desired: written with each command

constexpr char EVENT_BOOT[] = "boot";            // First report after a restart
constexpr char EVENT_HEARTBEAT[] = "heartbeat";  // Periodic report, nothing changed

constexpr char ORIGIN_BOOT[] = "boot";    // State restored at boot (NVS or /get)
constexpr char ORIGIN_VOICE[] = "voice";  // Command from the Alexa skill
constexpr char ORIGIN_CLOUD[] = "cloud";  // Command from the control Lambda (C1)
constexpr char ORIGIN_EDGE[] = "edge";    // Automatic rule on the board (E1)

// Distinct events that fall inside MIN_REPORT_INTERVAL_MS are queued and
// published one per interval, highest priority first; the state itself is
// never lost (every report carries the full "reported").
constexpr uint8_t PRIORITY_HEARTBEAT = 0;  // Lowest: nothing better to report
constexpr size_t MAX_PENDING_EVENTS = 4;   // Queued distinct events per component and reporter

constexpr int64_t DEVICE_TS_UNKNOWN = 0;  // device_ts before the NTP sync
constexpr size_t MAX_CONSUMED_KEYS = 4;   // desired keys a component clears per report
}  // namespace report_doc

/**
 * Connection status LED (white) of both boards; each pin is in its
 * config_<board>.h. On board 2 it is optional (GPIO33, not wired on the model). Patterns, from highest priority:
 * portal open: short flash (PORTAL_ON_MS on, PORTAL_OFF_MS off);
 * no WiFi: fast blink; WiFi without MQTT: slow blink; online: steady on.
 */
namespace status_led {
constexpr int NO_LED = -1;                       // Board without a status LED
constexpr uint32_t BLINK_WIFI_DOWN_MS = 200;     // Half period without WiFi [ms]
constexpr uint32_t BLINK_SHADOW_DOWN_MS = 1000;  // Half period without MQTT [ms]
constexpr uint32_t PORTAL_ON_MS = 100;           // Flash while the portal is open [ms]
constexpr uint32_t PORTAL_OFF_MS = 900;          // Dark time between flashes [ms]
}  // namespace status_led

/** Serial protocol of the *_local_test builds. */
namespace local_test {
constexpr uint16_t MAX_LINE_LENGTH = 512;  // Longest Serial line [characters]
}  // namespace local_test

}  // namespace config
