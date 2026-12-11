#pragma once

#include <Arduino.h>

namespace accessable {
void initializeMqtt();
void updateMqtt(uint32_t now);
void mqttLoop();
bool isMqttConnected();
void publishStatus(const char* status);
void publishEvent(const char* event);
void publishTelemetry(uint32_t now);
}  // namespace accessable
