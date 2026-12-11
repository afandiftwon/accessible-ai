
#include <Arduino.h>

#include "../include/config.h"
#include "../include/system_data.h"
#include "buzzer_manager.h"
#include "display_manager.h"
#include "mqtt_manager.h"
#include "system_monitor.h"
#include "ultrasonic_manager.h"
#include "wifi_manager.h"

namespace {
uint32_t lastSensorMs = 0;
uint32_t lastTelemetryMs = 0;
uint32_t lastOledMs = 0;
}  // namespace

void setup() {
  Serial.begin(115200);
  accessable::initializeSystemMonitor();
  accessable::initializeUltrasonic();
  accessable::initializeBuzzer();
  accessable::initializeDisplay();
  accessable::initializeWiFi();
  accessable::initializeMqtt();
}

void loop() {
  const uint32_t now = millis();

  accessable::updateWiFi(now);
  accessable::updateMqtt(now);
  accessable::mqttLoop();
  accessable::updateSystemMonitor(now);

  if (now - lastSensorMs >= accessable::config::SENSOR_INTERVAL_MS) {
    lastSensorMs = now;
    accessable::readUltrasonic(now);
  }
  accessable::updateBuzzer(now);

  if (now - lastTelemetryMs >= accessable::config::TELEMETRY_INTERVAL_MS) {
    lastTelemetryMs = now;
    accessable::publishTelemetry(now);
  }
  if (now - lastOledMs >= accessable::config::OLED_INTERVAL_MS) {
    lastOledMs = now;
    accessable::updateDisplay(now);
  }
}
