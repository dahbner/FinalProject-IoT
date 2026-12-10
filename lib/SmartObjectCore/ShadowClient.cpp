#include "ShadowClient.h"

#include <WiFi.h>

#include "EventLog.h"
#include "config_common.h"

ShadowClient::ShadowClient(const WifiConnection& wifi, const Settings& settings)
    : wifi_(wifi), settings_(settings), mqtt_(tlsClient_) {}

void ShadowClient::begin() {
  namespace api = config::shadow_api;
  namespace net = config::network;

  // Thing and MQTT client ID: smartloft-<LINK_CODE><suffix>.
  thingName_ = String(config::device::THING_NAME_PREFIX) +
               String(config::device::LINK_CODE) + settings_.thingSuffix;

  const String base = String(api::TOPIC_PREFIX) + thingName_;
  updateTopic_ = base + api::TOPIC_UPDATE;
  deltaTopic_ = base + api::TOPIC_UPDATE_DELTA;
  updateRejectedTopic_ = base + api::TOPIC_UPDATE_REJECTED;
  getTopic_ = base + api::TOPIC_GET;
  getAcceptedTopic_ = base + api::TOPIC_GET_ACCEPTED;
  getRejectedTopic_ = base + api::TOPIC_GET_REJECTED;

  tlsClient_.setCACert(settings_.rootCa);
  tlsClient_.setCertificate(settings_.certificate);
  tlsClient_.setPrivateKey(settings_.privateKey);
  tlsClient_.setTimeout(net::TLS_CONNECT_TIMEOUT_S);
  tlsClient_.setHandshakeTimeout(net::TLS_HANDSHAKE_TIMEOUT_S);

  mqtt_.setServer(settings_.endpoint, net::MQTT_PORT);
  mqtt_.setBufferSize(net::MQTT_BUFFER_SIZE);
  mqtt_.setKeepAlive(net::MQTT_KEEPALIVE_S);
  mqtt_.setSocketTimeout(net::MQTT_SOCKET_TIMEOUT_S);
  mqtt_.setCallback([this](char* topic, uint8_t* payload, unsigned int length) {
    onMessage(topic, payload, length);
  });
}

void ShadowClient::update(uint32_t nowMs) {
  if (!wifi_.isConnected()) {
    markDisconnected();
    wifiWasDown_ = true;
    return;
  }
  if (wifiWasDown_) {
    // WiFi is back: the first attempt goes now, without the backoff.
    wifiWasDown_ = false;
    failedAttempts_ = 0;
    attemptedConnection_ = false;
  }

  if (mqtt_.connected()) {
    mqtt_.loop();
    requestShadowIfDue(nowMs);
    return;
  }

  markDisconnected();
  if (!attemptedConnection_ || nowMs - lastAttemptMs_ >= retryDelayMs_) {
    connect();
  }
}

bool ShadowClient::isConnected() const {
  return mqtt_.connected();
}

bool ShadowClient::publishReported(const char* payload) {
  return mqtt_.publish(updateTopic_.c_str(), payload);
}

uint32_t ShadowClient::disconnections() const {
  return disconnections_;
}

void ShadowClient::connect() {
  attemptedConnection_ = true;
  if (endpointResolved_) {
    connectSession();
  } else {
    resolveEndpoint();
  }
}

void ShadowClient::resolveEndpoint() {
  const uint32_t startMs = millis();
  EventLog::recordf("MQTT_DNS", "host=endpoint");
  IPAddress ip;
  const bool resolved = WiFi.hostByName(settings_.endpoint, ip) == 1;
  const uint32_t dnsMs = millis() - startMs;
  if (!resolved) {
    onAttemptFailed("dns", startMs, dnsMs);
    return;
  }
  endpointIp_ = ip;
  endpointResolved_ = true;
  cachedIpFailures_ = 0;
  EventLog::recordf("MQTT_DNS_OK", "dns_ms=%lu", static_cast<unsigned long>(dnsMs));
  // The connection is a separate call, in the next loop: each blocking call
  // stays shorter and the components run in between.
  attemptedConnection_ = false;
}

void ShadowClient::connectSession() {
  namespace net = config::network;
  EventLog::recordf("MQTT_CONNECTING", "client_id=%s", thingName_.c_str());
  tlsClient_.stop();  // Releases any socket left by a previous session.

  // TCP + TLS to the cached IP; the host name is still sent for SNI.
  const uint32_t startMs = millis();
  const bool tlsUp =
      tlsClient_.connect(endpointIp_, net::MQTT_PORT, settings_.endpoint,
                         settings_.rootCa, settings_.certificate,
                         settings_.privateKey) == 1;
  const uint32_t tlsMs = millis() - startMs;
  if (!tlsUp) {
    if (++cachedIpFailures_ >= net::DNS_REFRESH_AFTER_FAILURES) {
      endpointResolved_ = false;  // The IP may have changed: resolve again.
      cachedIpFailures_ = 0;
    }
    onAttemptFailed("tls", startMs, tlsMs);
    return;
  }
  cachedIpFailures_ = 0;

  // The socket is already open, so PubSubClient only sends CONNECT.
  const uint32_t mqttStartMs = millis();
  const bool connected = mqtt_.connect(thingName_.c_str());
  const uint32_t mqttMs = millis() - mqttStartMs;
  if (!connected) {
    onAttemptFailed("mqtt", startMs, mqttMs);
    return;
  }
  // The retry interval starts when an attempt ends, never before.
  lastAttemptMs_ = millis();
  failedAttempts_ = 0;
  // If this session drops later, the first retry waits only the base time.
  retryDelayMs_ = net::MQTT_RETRY_INTERVAL_MS;
  EventLog::recordf("MQTT_TIMING", "tls_ms=%lu mqtt_ms=%lu blocked_ms=%lu",
                    static_cast<unsigned long>(tlsMs),
                    static_cast<unsigned long>(mqttMs),
                    static_cast<unsigned long>(lastAttemptMs_ - startMs));
  onConnected(lastAttemptMs_);
}

void ShadowClient::onAttemptFailed(const char* stage, uint32_t startMs,
                                   uint32_t stageMs) {
  namespace net = config::network;
  lastAttemptMs_ = millis();
  if (failedAttempts_ < UINT8_MAX) {
    ++failedAttempts_;
  }
  // 5 s, 10 s, 20 s, then the maximum.
  uint32_t delayMs = net::MQTT_RETRY_INTERVAL_MS;
  for (uint8_t i = 1; i < failedAttempts_ && delayMs < net::MQTT_RETRY_MAX_INTERVAL_MS; ++i) {
    delayMs *= 2;
  }
  retryDelayMs_ = min(delayMs, net::MQTT_RETRY_MAX_INTERVAL_MS);
  EventLog::recordf("MQTT_CONNECT_FAILED",
                    "stage=%s state=%d stage_ms=%lu blocked_ms=%lu failures=%u next_retry_ms=%lu",
                    stage, mqtt_.state(), static_cast<unsigned long>(stageMs),
                    static_cast<unsigned long>(lastAttemptMs_ - startMs),
                    failedAttempts_, static_cast<unsigned long>(retryDelayMs_));
}

void ShadowClient::onConnected(uint32_t nowMs) {
  sessionActive_ = true;
  EventLog::record("MQTT_CONNECTED");

  const uint8_t qos = config::network::MQTT_SUBSCRIBE_QOS;
  const bool subscribed = mqtt_.subscribe(deltaTopic_.c_str(), qos) &&
                          mqtt_.subscribe(getAcceptedTopic_.c_str(), qos) &&
                          mqtt_.subscribe(getRejectedTopic_.c_str(), qos) &&
                          mqtt_.subscribe(updateRejectedTopic_.c_str(), qos);
  if (!subscribed) {
    EventLog::record("MQTT_SUBSCRIBE_FAILED");
    mqtt_.disconnect();
    return;
  }

  // PubSubClient does not expose SUBACK, so /get waits for subscriptions.
  getPending_ = true;
  nextGetMs_ = nowMs + config::network::GET_AFTER_SUBSCRIBE_MS;
}

void ShadowClient::markDisconnected() {
  if (!sessionActive_) {
    return;
  }
  sessionActive_ = false;
  getPending_ = false;
  ++disconnections_;
  EventLog::recordf("MQTT_LOST", "state=%d count=%lu", mqtt_.state(),
                    static_cast<unsigned long>(disconnections_));
}

void ShadowClient::requestShadowIfDue(uint32_t nowMs) {
  if (!getPending_ || static_cast<int32_t>(nowMs - nextGetMs_) < 0) {
    return;
  }
  nextGetMs_ = nowMs + config::network::GET_RESPONSE_TIMEOUT_MS;
  if (mqtt_.publish(getTopic_.c_str(), "")) {
    EventLog::record("GET_TX");
  } else {
    EventLog::record("GET_TX_FAILED");
  }
}

void ShadowClient::onMessage(const char* topic, const uint8_t* payload,
                             size_t length) {
  if (deltaTopic_ == topic) {
    handleDelta(payload, length);
  } else if (getAcceptedTopic_ == topic) {
    getPending_ = false;
    handleGetAccepted(payload, length);
  } else if (getRejectedTopic_ == topic) {
    onGetRejected(payload, length);
  } else if (updateRejectedTopic_ == topic) {
    EventLog::recordf("UPDATE_REJECTED", "%.*s", static_cast<int>(length),
                      reinterpret_cast<const char*>(payload));
  }
}

void ShadowClient::onGetRejected(const uint8_t* payload, size_t length) {
  EventLog::recordf("GET_REJECTED", "%.*s", static_cast<int>(length),
                    reinterpret_cast<const char*>(payload));

  JsonDocument document;
  if (deserializeJson(document, payload, length)) {
    return;  // The pending /get will be sent again.
  }
  if (document["code"] == config::shadow_api::ERROR_CODE_NOT_FOUND) {
    getPending_ = false;  // No document yet: the first report creates it.
    notifySynced();
  }
}
