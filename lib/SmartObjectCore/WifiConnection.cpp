#include "WifiConnection.h"

#include <WiFi.h>

#include <vector>

#include "EventLog.h"
#include "config_common.h"

namespace {

/**
 * True while the station is associated and has an IP. WiFi.status() is not
 * enough: when the access point leaves with reason AUTH_EXPIRE (an iPhone
 * hotspot turned off) the Arduino core keeps WL_CONNECTED, but it always
 * clears these event bits on a disconnect.
 */
bool stationLinked() {
  const int linkBits = STA_CONNECTED_BIT | STA_HAS_IP_BIT;
  return WiFi.status() == WL_CONNECTED &&
         (WiFiGenericClass::getStatusBits() & linkBits) == linkBits;
}

}  // namespace

WifiConnection::WifiConnection(const char* portalPassword,
                               const char* thingSuffix)
    : portalPassword_(portalPassword),
      apName_(String(config::device::THING_NAME_PREFIX) +
              String(config::device::LINK_CODE) + thingSuffix) {}

void WifiConnection::begin() {
  pinMode(config::portal::BUTTON_PIN, INPUT_PULLUP);

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // Modem sleep would delay incoming Shadow deltas.

  portal_.setDebugOutput(false);  // The board logs its own events.
  portal_.setConfigPortalBlocking(false);
  portal_.setConfigPortalTimeout(config::portal::TIMEOUT_S);
  portal_.setConnectTimeout(config::portal::CONNECT_TIMEOUT_S);
  // Only the network page, the info page and exit: no firmware update or
  // erase from the portal.
  std::vector<const char*> menu = {"wifi", "info", "exit"};
  portal_.setMenu(menu);
  // Runs when the form is sent, before WiFiManager tries the network; the
  // save callback below only runs if that network accepted the password.
  portal_.setPreSaveConfigCallback([this] {
    credentialsSubmitted_ = true;
    EventLog::record("WIFI_CREDENTIALS_SUBMITTED");
  });
  portal_.setSaveConfigCallback([] {
    EventLog::recordf("WIFI_CREDENTIALS_SAVED", "ssid=%s", WiFi.SSID().c_str());
  });

  const uint32_t nowMs = millis();
  lastAttemptMs_ = nowMs;
  disconnectedSinceMs_ = nowMs;
  if (portal_.getWiFiIsSaved()) {
    EventLog::recordf("WIFI_CONNECTING", "ssid=%s",
                      portal_.getWiFiSSID(true).c_str());
  }
  // Joins the saved network (blocking, at most CONNECT_TIMEOUT_S). Without a
  // saved network, or if it fails, it opens the portal and returns at once.
  if (!portal_.autoConnect(apName_.c_str(), portalPassword_)) {
    portalActive_ = true;
    EventLog::recordf("WIFI_PORTAL_OPEN", "ap=%s reason=%s", apName_.c_str(),
                      portal_.getWiFiIsSaved() ? "connect_failed" : "no_saved_network");
  }
}

void WifiConnection::update(uint32_t nowMs) {
  if (portalActive_) {
    portal_.process();  // Tries a sent network synchronously, within this call.
    if (credentialsSubmitted_) {
      credentialsSubmitted_ = false;
      if (!stationLinked()) {
        // Wrong password or network out of reach: the portal stays open.
        EventLog::record("WIFI_CREDENTIALS_FAILED");
      }
    }
  }
  trackPortal(nowMs);
  trackLink(nowMs);
  updateButton(nowMs);
  if (!connected_ && !portalActive_) {
    retrySavedNetwork(nowMs);
  }
}

bool WifiConnection::isConnected() const {
  return connected_;
}

bool WifiConnection::isPortalActive() const {
  return portalActive_;
}

uint32_t WifiConnection::disconnections() const {
  return disconnections_;
}

void WifiConnection::openPortal(const char* reason, uint32_t nowMs) {
  if (portalActive_) {
    return;
  }
  portal_.startConfigPortal(apName_.c_str(), portalPassword_);
  portalActive_ = true;
  disconnectedSinceMs_ = nowMs;
  EventLog::recordf("WIFI_PORTAL_OPEN", "ap=%s reason=%s", apName_.c_str(),
                    reason);
}

void WifiConnection::trackPortal(uint32_t nowMs) {
  if (!portalActive_) {
    return;
  }
  // The saved network came back while the portal was open: the portal is no
  // longer needed (it was not opened to change networks). After a network
  // sent from the portal connects, WiFiManager has already shut the portal
  // down; stopping it again dereferences its freed web server.
  if (stationLinked() && !buttonHandled_ &&
      portal_.getConfigPortalActive()) {
    portal_.stopConfigPortal();
  }
  if (!portal_.getConfigPortalActive()) {
    const char* reason = stationLinked() ? "connected" : "timeout";
    portalActive_ = false;
    buttonHandled_ = false;
    // Without a link, the saved network gets a full retry period again,
    // starting with an attempt right now, before the portal reopens.
    disconnectedSinceMs_ = nowMs;
    lastAttemptMs_ = nowMs - config::network::WIFI_RETRY_INTERVAL_MS;
    EventLog::recordf("WIFI_PORTAL_CLOSED", "reason=%s", reason);
  }
}

void WifiConnection::trackLink(uint32_t nowMs) {
  const bool linkUp = stationLinked();
  if (linkUp == connected_) {
    return;
  }
  connected_ = linkUp;
  if (connected_) {
    EventLog::recordf("WIFI_CONNECTED", "ssid=%s ip=%s", WiFi.SSID().c_str(),
                      WiFi.localIP().toString().c_str());
  } else {
    ++disconnections_;
    disconnectedSinceMs_ = nowMs;
    EventLog::recordf("WIFI_LOST", "count=%lu",
                      static_cast<unsigned long>(disconnections_));
  }
}

void WifiConnection::retrySavedNetwork(uint32_t nowMs) {
  // Too long without the saved network (or without any): ask the user.
  if (!portal_.getWiFiIsSaved() ||
      nowMs - disconnectedSinceMs_ >= config::portal::REOPEN_AFTER_DISCONNECT_MS) {
    openPortal(portal_.getWiFiIsSaved() ? "network_unavailable" : "no_saved_network",
               nowMs);
    return;
  }
  if (nowMs - lastAttemptMs_ >= config::network::WIFI_RETRY_INTERVAL_MS) {
    lastAttemptMs_ = nowMs;
    EventLog::recordf("WIFI_CONNECTING", "ssid=%s",
                      portal_.getWiFiSSID(true).c_str());
    // reconnect() (disconnect, then connect to the saved network) instead of
    // begin(): after an AUTH_EXPIRE drop the core still reports WL_CONNECTED,
    // and begin() skips the connection in that state (PF-A09).
    if (!WiFi.reconnect()) {
      WiFi.begin();  // Station not started: start it with the saved network.
    }
  }
}

void WifiConnection::updateButton(uint32_t nowMs) {
  const bool pressed = digitalRead(config::portal::BUTTON_PIN) == LOW;
  if (!pressed) {
    buttonDown_ = false;
    return;
  }
  if (!buttonDown_) {
    buttonDown_ = true;
    buttonDownSinceMs_ = nowMs;
    return;
  }
  if (!portalActive_ &&
      nowMs - buttonDownSinceMs_ >= config::portal::BUTTON_HOLD_MS) {
    // Opened on purpose to change networks: stays open even while the
    // current network is connected, until the user saves, exits or it
    // times out.
    buttonHandled_ = true;
    openPortal("button", nowMs);
  }
}
