
#include <Arduino.h>
#include <WiFi.h>

#include "wifi_manager.h"
#include "config.h"

namespace WiFiManager {

namespace {
    uint32_t lastReconnectAttempt = 0;
    bool initialized = false;
}

bool begin() {
    Serial.println("[WIFI] Initializing...");

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    const uint32_t startAttempt = millis();

    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - startAttempt >= WIFI_CONNECT_TIMEOUT_MS) {
            Serial.println("[WIFI] Connection timeout.");
            return false;
        }

        delay(250);
        Serial.print(".");
    }

    initialized = true;
    lastReconnectAttempt = millis();

    Serial.println("\n[WIFI] Connected.");
    Serial.println(WiFi.localIP());

    return true;
}

void maintain() {
    if (WiFi.status() == WL_CONNECTED) {
        initialized = true;
        return;
    }

    const uint32_t now = millis();

    if (now - lastReconnectAttempt < WIFI_RECONNECT_INTERVAL_MS) {
        return;
    }

    lastReconnectAttempt = now;

    if (!initialized) {
        Serial.println("[WIFI] Initial connection retry...");
    } else {
        Serial.println("[WIFI] Connection lost. Reconnecting...");
    }

    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

bool isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

}
