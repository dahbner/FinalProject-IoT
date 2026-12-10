#pragma once

#include <PubSubClient.h>
#include <WString.h>
#include <WiFiClientSecure.h>

#include "ShadowClientSettings.h"
#include "ShadowTransport.h"
#include "WifiConnection.h"

/**
 * @brief Connects to the classic Device Shadow using MQTT over TLS.
 *
 * On every connection it subscribes to the Shadow topics and requests the full
 * document, so a desired state set while offline is applied on return.
 *
 * PubSubClient connects synchronously, so a connection attempt holds the loop.
 * To keep that short without Internet (D-08): the DNS lookup is a call of its
 * own and its result is cached, the TCP limit is short, and retries back off
 * after each failure. Every attempt logs the time of each stage (dns_ms,
 * tls_ms, mqtt_ms) and how long the loop was blocked.
 */
class ShadowClient : public ShadowTransport {
 public:
  using Settings = ShadowClientSettings;

  ShadowClient(const WifiConnection& wifi, const Settings& settings);

  void begin() override;
  void update(uint32_t nowMs) override;
  bool isConnected() const override;
  bool publishReported(const char* payload) override;
  uint32_t disconnections() const override;

 private:
  void connect();
  void resolveEndpoint();
  void connectSession();
  void onAttemptFailed(const char* stage, uint32_t startMs, uint32_t stageMs);
  void onConnected(uint32_t nowMs);
  void markDisconnected();
  void requestShadowIfDue(uint32_t nowMs);
  void onMessage(const char* topic, const uint8_t* payload, size_t length);
  void onGetRejected(const uint8_t* payload, size_t length);

  const WifiConnection& wifi_;
  const Settings settings_;
  WiFiClientSecure tlsClient_;
  mutable PubSubClient mqtt_;

  String thingName_;
  String updateTopic_;
  String deltaTopic_;
  String updateRejectedTopic_;
  String getTopic_;
  String getAcceptedTopic_;
  String getRejectedTopic_;

  bool sessionActive_ = false;
  bool attemptedConnection_ = false;
  bool getPending_ = false;
  uint32_t disconnections_ = 0;
  uint32_t lastAttemptMs_ = 0;
  uint32_t retryDelayMs_ = 0;      // Wait before the next attempt [ms]
  uint8_t failedAttempts_ = 0;     // Failed attempts in a row
  uint8_t cachedIpFailures_ = 0;   // Failed attempts in a row with the cached IP
  bool endpointResolved_ = false;
  IPAddress endpointIp_;
  bool wifiWasDown_ = true;
  uint32_t nextGetMs_ = 0;
};
