<<<<<<< HEAD
// include/config.h
#pragma once

// Pinout ESP32 DevKit V1 (Single Source of Truth)
#define OLED_SDA_PIN 21
#define OLED_SCL_PIN 22
#define OLED_WIDTH   128
#define OLED_HEIGHT  64
#define OLED_ADDR    0x3C

#define TRIG_PIN     25
#define ECHO_PIN     26
#define BUZZER_PIN   27

// Wi-Fi & HiveMQ Cloud (TLS port 8883)
static const char* WIFI_SSID         = "NAMA_HOTSPOT_ANDA";
static const char* WIFI_PASSWORD     = "PASSWORD_HOTSPOT";
static const char* MQTT_HOST         = "xxxx.s1.eu.hivemq.cloud";
static const int   MQTT_PORT         = 8883;
static const char* MQTT_USER         = "USER_HIVEMQ";
static const char* MQTT_PASS         = "PASS_HIVEMQ";
static const char* DEVICE_ID         = "accessable-001";

static const char* TOPIC_DETECTION   = "accessable-001/detection";
static const char* TOPIC_TELEMETRY   = "accessable-001/telemetry";
static const char* TOPIC_STATUS      = "accessable-001/status";

// Timing & Threshold Baseline
static const unsigned long ULTRASONIC_INTERVAL_MS = 100;
static const unsigned long ECHO_TIMEOUT_US       = 25000; // 25 ms
static const unsigned long TELEMETRY_INTERVAL_MS = 1000;
static const unsigned long STALE_THRESHOLD_MS    = 1500;  // Kalibrasi pasca-uji lapangan
static const float         HYSTERESIS_CM         = 2.0f;
=======
#pragma once

#include <Arduino.h>

namespace accessable {
namespace config {
constexpr uint8_t OLED_SDA = 21;
constexpr uint8_t OLED_SCL = 22;
constexpr uint8_t TRIG_PIN = 25;
constexpr uint8_t ECHO_PIN = 26;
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
constexpr char MQTT_HOST[] = "xxxx.s1.eu.hivemq.cloud";
constexpr uint16_t MQTT_PORT = 8883;
constexpr char MQTT_USERNAME[] = "CHANGE_ME";
constexpr char MQTT_PASSWORD[] = "CHANGE_ME";
constexpr char WIFI_SSID[] = "CHANGE_ME";
constexpr char WIFI_PASSWORD[] = "CHANGE_ME";

constexpr char TOPIC_DETECTION[] = "accessable-001/detection";
constexpr char TOPIC_TELEMETRY[] = "accessable-001/telemetry";
constexpr char TOPIC_STATUS[] = "accessable-001/status";
constexpr char TOPIC_EVENTS[] = "accessable-001/events";
constexpr char LWT_OFFLINE[] =
    "{\"device_id\":\"accessable-001\",\"status\":\"offline\",\"uptime_ms\":0}";
}  // namespace config
}  // namespace accessable
>>>>>>> b0185e8 (ini firmware esp32-main)
