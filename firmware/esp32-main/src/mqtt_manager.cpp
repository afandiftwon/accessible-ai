#include "mqtt_manager.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <MQTT.h>
#include <WiFiClientSecure.h>

#include "config.h"
#include "system_data.h"
#include "buzzer_manager.h"
#include "detection_receiver.h"
#include "distance_processor.h"
#include "wifi_manager.h"

namespace accessable {
namespace {
WiFiClient localClient;
WiFiClientSecure secureClient;
MQTTClient mqtt(2048, 2048);
uint32_t lastAttemptMs = 0;
uint32_t backoffMs = 1000;

void mqttMessage(MQTTClient* client, char topic[], char payload[], int length) {
  (void)client;
  processDetectionPayload(topic, payload, length);
}
}  // namespace

void initializeMqtt() {
  if (config::MQTT_TLS) {
    secureClient.setInsecure();
    secureClient.setTimeout(config::MQTT_SOCKET_TIMEOUT_SECONDS);
    secureClient.setHandshakeTimeout(config::MQTT_HANDSHAKE_TIMEOUT_SECONDS);
    mqtt.begin(config::MQTT_HOST, config::MQTT_PORT, secureClient);
  } else {
    localClient.setTimeout(config::MQTT_SOCKET_TIMEOUT_SECONDS);
    mqtt.begin(config::MQTT_HOST, config::MQTT_PORT, localClient);
  }
  mqtt.onMessageAdvanced(mqttMessage);
  mqtt.setKeepAlive(30);
  mqtt.setTimeout(250);
  mqtt.setWill(config::TOPIC_STATUS, config::LWT_OFFLINE, true, 1);
}

void mqttLoop() {
  mqtt.loop();
  systemState.mqttConnected = mqtt.connected();
}

bool isMqttConnected() {
  systemState.mqttConnected = mqtt.connected();
  return systemState.mqttConnected;
}

void publishStatus(const char* status) {
  if (!mqtt.connected()) return;
  JsonDocument payload;
  payload["device_id"] = config::DEVICE_ID;
  payload["device"] = "esp32-devkit";
  payload["status"] = status;
  payload["timestamp"] = nullptr;
  payload["uptime_ms"] = millis();
  char json[192];
  serializeJson(payload, json, sizeof(json));
  mqtt.publish(config::TOPIC_STATUS, json, true, 1);
}

void publishEvent(const char* event) {
  if (!mqtt.connected()) return;
  JsonDocument payload;
  payload["device_id"] = config::DEVICE_ID;
  payload["event"] = event;
  payload["uptime_ms"] = millis();
  char json[192];
  serializeJson(payload, json, sizeof(json));
  mqtt.publish(config::TOPIC_EVENTS, json, false, 1);
}

void updateMqtt(uint32_t now) {
  if (mqtt.connected()) {
    systemState.mqttConnected = true;
    return;
  }
  systemState.mqttConnected = false;

  if (!isWiFiConnected() ||
      (lastAttemptMs != 0 && now - lastAttemptMs < backoffMs)) {
    return;
  }
  lastAttemptMs = now;

  const bool connected =
      strcmp(config::MQTT_USERNAME, "CHANGE_ME") != 0 &&
      config::MQTT_USERNAME[0] != '\0'
          ? mqtt.connect(config::DEVICE_ID, config::MQTT_USERNAME,
                         config::MQTT_PASSWORD)
          : mqtt.connect(config::DEVICE_ID);
  if (connected) {
    backoffMs = 1000;
    mqtt.subscribe(config::TOPIC_DETECTION, 1);
    publishStatus("online");
  } else {
    backoffMs = min<uint32_t>(backoffMs * 2, 30000);
  }
}

void publishTelemetry(uint32_t now) {
  if (!mqtt.connected()) return;

  const bool sensorFresh = isDistanceFresh(systemState.distance, now);

  JsonDocument payload;
  payload["device_id"] = config::DEVICE_ID;
  payload["sequence"] = systemState.telemetrySequence++;
  payload["timestamp"] = nullptr;
  payload["uptime_ms"] = now;

  JsonObject distanceJson = payload["distance"].to<JsonObject>();
  if (sensorFresh) distanceJson["value_cm"] = systemState.distance.valueCm;
  else distanceJson["value_cm"] = nullptr;
  distanceJson["valid"] = sensorFresh;

  JsonObject buzzerJson = payload["buzzer"].to<JsonObject>();
  buzzerJson["state"] =
      systemState.buzzer.pattern == BuzzerPattern::OFF ? "inactive" : "active";
  buzzerJson["pattern"] = buzzerPatternName();

  JsonObject systemJson = payload["system"].to<JsonObject>();
  systemJson["wifi"] = systemState.wifiConnected;
  systemJson["mqtt"] = mqtt.connected();
  systemJson["ultrasonic"] = sensorFresh;
  systemJson["oled"] = systemState.oledAvailable;
  systemJson["buzzer"] =
      systemState.buzzer.pattern != BuzzerPattern::OFF;

  char buffer[768];
  serializeJson(payload, buffer, sizeof(buffer));
  mqtt.publish(config::TOPIC_TELEMETRY, buffer, false, 0);
}
}  // namespace accessable
