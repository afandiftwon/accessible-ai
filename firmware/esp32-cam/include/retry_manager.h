
#pragma once

#include <Arduino.h>

namespace RetryManager {
    void begin();
    bool canRetry(uint8_t attempt);
    uint32_t getDelay(uint8_t attempt);
    void wait(uint8_t attempt);

}
