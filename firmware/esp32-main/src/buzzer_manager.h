#pragma once

#include <Arduino.h>

namespace accessable {
void initializeBuzzer();
void updateBuzzer(uint32_t now);
const char* buzzerPatternName();
const char* buzzerPatternDisplay();
}  // namespace accessable
