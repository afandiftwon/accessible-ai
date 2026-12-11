
#include <Arduino.h>

#include "capture_scheduler.h"
#include "config.h"

namespace CaptureScheduler {

namespace {
    uint32_t lastCaptureTime = 0;
    bool firstCapture = true;
}

void begin() {
    lastCaptureTime = millis();
    firstCapture = true;

    Serial.println("[SCHEDULER] Capture scheduler initialized.");
}

bool shouldCapture() {
    if (firstCapture) {
        return true;
    }

    const uint32_t now = millis();

    return (now - lastCaptureTime) >= CAPTURE_INTERVAL_MS;
}

void markCaptured() {
    lastCaptureTime = millis();
    firstCapture = false;
}

}
