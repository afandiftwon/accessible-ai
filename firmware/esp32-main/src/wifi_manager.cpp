#include "wifi_manager.h"

#include <WiFi.h>

#include "../include/config.h"
#include "../include/system_data.h"

namespace accessable {
namespace {
uint32_t lastAttemptMs = 0;
}  // namespace

void initializeWiFi() {
  WiFi.mode(WIFI_STA);
  updateWiFi(millis());
}

void updateWiFi(uint32_t now) {
  systemState.wifiConnected = WiFi.status() == WL_CONNECTED;
  if (systemState.wifiConnected ||
      (lastAttemptMs != 0 && now - lastAttemptMs < 5000)) {
    return;
  }
  lastAttemptMs = now;
  WiFi.begin(config::WIFI_SSID, config::WIFI_PASSWORD);
  systemState.wifiConnected = WiFi.status() == WL_CONNECTED;
}

bool isWiFiConnected() {
  systemState.wifiConnected = WiFi.status() == WL_CONNECTED;
  return systemState.wifiConnected;
}
}  // namespace accessable
