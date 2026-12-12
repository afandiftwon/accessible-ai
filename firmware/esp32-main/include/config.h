#pragma once

#include <Arduino.h>

namespace accessable {
namespace config {
constexpr uint8_t OLED_SDA = 32;
constexpr uint8_t OLED_SCL = 33;
constexpr uint8_t TRIG_PIN = 13;
constexpr uint8_t ECHO_PIN = 12;
constexpr uint8_t BUZZER_PIN = 27;
constexpr uint32_t SENSOR_INTERVAL_MS = 100;
constexpr uint32_t TELEMETRY_INTERVAL_MS = 1000;
constexpr uint32_t OLED_INTERVAL_MS = 300;
constexpr uint32_t DETECTION_MAX_AGE_MS = 1500;
constexpr uint32_t DISTANCE_MAX_AGE_MS = 500;
constexpr uint32_t BUZZER_FREQUENCY_HZ = 2000;
constexpr uint8_t BUZZER_PWM_CHANNEL = 0;
constexpr uint8_t BUZZER_PWM_RESOLUTION = 8;

constexpr char DEVICE_ID[] = "accessable-001";
constexpr char MQTT_HOST[] = "10.107.14.169";
constexpr uint16_t MQTT_PORT = 1883;
constexpr bool MQTT_TLS = false;
constexpr uint32_t MQTT_SOCKET_TIMEOUT_SECONDS = 2;
constexpr uint32_t MQTT_HANDSHAKE_TIMEOUT_SECONDS = 3;
constexpr char MQTT_USERNAME[] = "accessable_user";
constexpr char MQTT_PASSWORD[] = "rhafi";
constexpr char WIFI_SSID[] = "tes";
constexpr char WIFI_PASSWORD[] = "81818181";

constexpr char TOPIC_DETECTION[] = "accessable-001/detection";
constexpr char TOPIC_TELEMETRY[] = "accessable-001/telemetry";
constexpr char TOPIC_STATUS[] = "accessable-001/status";
constexpr char TOPIC_EVENTS[] = "accessable-001/events";
constexpr char LWT_OFFLINE[] =
    "{\"device_id\":\"accessable-001\",\"device\":\"esp32-devkit\",\"status\":\"offline\",\"uptime_ms\":0}";
}  // namespace config
}  // namespace accessable
