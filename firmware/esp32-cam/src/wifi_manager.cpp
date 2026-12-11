#include <Arduino.h>
#include <WiFi.h>

#include "wifi_manager.h"
#include "config.h"

namespace WiFiManager {

namespace {
    bool initialized = false;
    bool connecting = false;

    uint8_t reconnectAttempt = 0;

    uint32_t connectStartedAt = 0;
    uint32_t nextReconnectAt = 0;

    uint32_t getReconnectDelay() {
        uint32_t delayMs = WIFI_RECONNECT_INITIAL_DELAY_MS;

        for (uint8_t i = 0; i < reconnectAttempt; i++) {
            if (delayMs >= WIFI_RECONNECT_MAX_DELAY_MS / 2) {
                return WIFI_RECONNECT_MAX_DELAY_MS;
            }

            delayMs *= 2;
        }

        return delayMs;
    }

    void scheduleReconnect() {
        uint32_t delayMs = getReconnectDelay();

        Serial.printf(
            "[WIFI] Next reconnect in %lu ms.\n",
            static_cast<unsigned long>(delayMs)
        );

        nextReconnectAt = millis() + delayMs;

        if (reconnectAttempt < 10) {
            reconnectAttempt++;
        }

        connecting = false;
    }

    void startConnection() {
        Serial.println("[WIFI] Starting connection attempt...");

        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

        connectStartedAt = millis();
        connecting = true;
    }
}

// =====================================================
// BEGIN
// =====================================================

bool begin() {
    Serial.println("[WIFI] Initializing...");

    WiFi.mode(WIFI_STA);

    // Reconnection will be managed manually.
    WiFi.setAutoReconnect(false);

    startConnection();

    const uint32_t startAttempt = millis();

    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - startAttempt >= WIFI_CONNECT_TIMEOUT_MS) {
            Serial.println("[WIFI] Initial connection timeout.");

            scheduleReconnect();

            return false;
        }

        delay(250);
    }

    initialized = true;
    connecting = false;
    reconnectAttempt = 0;

    Serial.println("[WIFI] Connected.");
    Serial.print("[WIFI] IP Address: ");
    Serial.println(WiFi.localIP());

    return true;
}

// =====================================================
// MAINTAIN
// =====================================================

void maintain() {
    const uint32_t now = millis();

    // Connection established.
    if (WiFi.status() == WL_CONNECTED) {
        if (!initialized || connecting) {
            Serial.println("[WIFI] Connection established.");

            Serial.print("[WIFI] IP Address: ");
            Serial.println(WiFi.localIP());
        }

        initialized = true;
        connecting = false;
        reconnectAttempt = 0;

        return;
    }

    // Connection attempt is still running.
    if (connecting) {
        if (now - connectStartedAt < WIFI_CONNECT_TIMEOUT_MS) {
            return;
        }

        Serial.println("[WIFI] Connection attempt timeout.");

        WiFi.disconnect();

        scheduleReconnect();

        return;
    }

    // Wait until the next reconnect schedule.
    if (static_cast<int32_t>(now - nextReconnectAt) < 0) {
        return;
    }

    if (initialized) {
        Serial.println("[WIFI] Connection lost.");
    } else {
        Serial.println("[WIFI] Initial connection retry.");
    }

    startConnection();
}

// =====================================================
// CONNECTION STATUS
// =====================================================

bool isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

}