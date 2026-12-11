#include <Arduino.h>
#include "retry_manager.h"
#include "config.h"

namespace RetryManager {

namespace {
    constexpr uint32_t INITIAL_DELAY_MS = 500;
    constexpr uint32_t MAX_DELAY_MS = 8000;
}

void begin() {}

bool canRetry(uint8_t attempt) {
    return attempt < HTTP_MAX_RETRIES;
}

uint32_t getDelay(uint8_t attempt) {
    uint32_t delayMs = INITIAL_DELAY_MS;

    for (uint8_t i = 0; i < attempt; i++) {
        if (delayMs >= MAX_DELAY_MS / 2) {
            return MAX_DELAY_MS;
        }

        delayMs *= 2;
    }

    return delayMs;
}

void wait(uint8_t attempt) {
    const uint32_t delayMs = getDelay(attempt);

    Serial.printf(
        "[RETRY] Waiting %lu ms before retry...\n",
        static_cast<unsigned long>(delayMs)
    );

    delay(delayMs);
}

}