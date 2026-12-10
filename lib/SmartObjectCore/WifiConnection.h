/**
 * @file WifiConnection.h
 * @brief WiFi station configured through a captive portal (WiFiManager).
 */
#pragma once

#include <Arduino.h>
#include <WiFiManager.h>
#include <stdint.h>

/**
 * @brief Keeps the WiFi station connected, with a captive portal to choose
 * the network, without blocking the main loop.
 *
 * The network is not compiled into the firmware (RF16). On boot the board
 * joins the network saved in flash; if there is none, or it cannot join it,
 * it opens its own access point with the WiFiManager portal, where the user
 * picks the SSID and types the password. The credentials stay in flash across
 * restarts. Holding the BOOT button reopens the portal at any time, to move
 * the board to another network without reprogramming it.
 *
 * The portal runs in non-blocking mode (process() in every loop), so the edge
 * rules, the watchdog and the LEDs keep working while it is open. The only
 * blocking steps are the connection attempts of WiFiManager itself: at boot
 * and when the user saves a network, each limited to
 * config::portal::CONNECT_TIMEOUT_S.
 *
 * While the portal is open, WiFiManager keeps the station off, so the saved
 * network is not retried until the portal closes (config::portal::TIMEOUT_S
 * without use). When it closes without a link, the saved network gets a new
 * retry period (REOPEN_AFTER_DISCONNECT_MS) before the portal opens again.
 */
class WifiConnection {
 public:
  /**
   * @param portalPassword WPA2 password of the portal access point (8 to 63
   *        characters); must outlive this object.
   * @param thingSuffix "-vent" or "-lights": the access point is named like
   *        the Thing, so the two boards can be told apart.
   */
  WifiConnection(const char* portalPassword, const char* thingSuffix);

  /** Joins the saved network, or opens the portal if there is none. */
  void begin();

  /**
   * Serves the portal, watches the BOOT button, tracks the link state and
   * retries the saved network while disconnected.
   */
  void update(uint32_t nowMs);

  /** @return true while the station has an IP address. */
  bool isConnected() const;

  /** @return true while the configuration portal is open. */
  bool isPortalActive() const;

  /** @return Times the link has been lost since boot. */
  uint32_t disconnections() const;

 private:
  void openPortal(const char* reason, uint32_t nowMs);
  void trackPortal(uint32_t nowMs);
  void trackLink(uint32_t nowMs);
  void retrySavedNetwork(uint32_t nowMs);
  void updateButton(uint32_t nowMs);

  WiFiManager portal_;
  const char* portalPassword_;
  String apName_;
  bool connected_ = false;
  bool portalActive_ = false;
  bool credentialsSubmitted_ = false;  // The portal form was sent in this process()
  uint32_t disconnections_ = 0;
  uint32_t lastAttemptMs_ = 0;
  uint32_t disconnectedSinceMs_ = 0;
  uint32_t buttonDownSinceMs_ = 0;
  bool buttonDown_ = false;
  bool buttonHandled_ = false;
};
