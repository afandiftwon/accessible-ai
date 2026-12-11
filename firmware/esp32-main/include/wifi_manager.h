#pragma once

#include <Arduino.h>

namespace accessable {
void initializeWiFi();
void updateWiFi(uint32_t now);
bool isWiFiConnected();
}  // namespace accessable
