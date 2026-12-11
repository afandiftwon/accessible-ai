#include "system_monitor.h"

#include "../include/system_data.h"
#include "mqtt_manager.h"
#include "wifi_manager.h"

namespace accessable {
SystemState systemState;

void initializeSystemMonitor() {
  systemState = SystemState();
  systemState.distance.valueCm = NAN;
}

void updateSystemMonitor(uint32_t now) {
  (void)now;
  systemState.wifiConnected = isWiFiConnected();
  systemState.mqttConnected = isMqttConnected();
}
}  // namespace accessable
