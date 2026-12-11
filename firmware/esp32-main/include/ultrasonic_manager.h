#pragma once

#include <Arduino.h>

namespace accessable {
void initializeUltrasonic();
void readUltrasonic(uint32_t now);
}  // namespace accessable
