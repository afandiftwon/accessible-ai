
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include "image_uploader.h"
#include "config.h"

namespace ImageUploader {

namespace {
    bool initialized = false;
    WiFiClientSecure secureClient;
    HTTPClient http;
}

bool begin() {
    // Development only.
    // Replace with setCACert() before production.
    secureClient.setInsecure();

    initialized = true;

    Serial.println("[UPLOAD] HTTP uploader initialized.");

    return true;
}

bool upload(const UploadPacket& packet) {
    if (!initialized) {
        Serial.println("[UPLOAD] ERROR: Uploader not initialized.");
        return false;
    }

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[UPLOAD] ERROR: WiFi disconnected.");
        return false;
    }

    if (packet.data == nullptr || packet.size == 0) {
        Serial.println("[UPLOAD] ERROR: Invalid image packet.");
        return false;
    }

    if (!http.begin(secureClient, SERVER_URL)) {
        Serial.println("[UPLOAD] ERROR: HTTP initialization failed.");
        return false;
    }

    http.setTimeout(HTTP_TIMEOUT_MS);

    http.addHeader("Content-Type", "image/jpeg");
    http.addHeader("Authorization", String("Bearer ") + API_TOKEN);
    http.addHeader("X-Device-Id", DEVICE_ID);
    http.addHeader("X-Sequence-Id", String(packet.sequence));

    Serial.printf(
        "[UPLOAD] Sending frame #%lu (%u bytes)...\n",
        static_cast<unsigned long>(packet.sequence),
        static_cast<unsigned int>(packet.size)
    );

    int responseCode = http.POST(
        packet.data,
        packet.size
    );

    bool success = responseCode == 200 || responseCode == 202;

    if (success) {
        Serial.printf(
            "[UPLOAD] Success. HTTP status: %d\n",
            responseCode
        );
    } else {
        Serial.printf(
            "[UPLOAD] Failed. HTTP status: %d\n",
            responseCode
        );

        if (responseCode < 0) {
            Serial.println(http.errorToString(responseCode));
        } else {
            Serial.println(http.getString());
        }
    }

    http.end();

    return success;
}

}
