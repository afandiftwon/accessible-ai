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