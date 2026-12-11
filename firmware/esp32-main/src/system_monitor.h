#pragma once

#include <Arduino.h>

namespace accessable {
void initializeSystemMonitor();
void updateSystemMonitor(uint32_t now);
}  // namespace accessable
