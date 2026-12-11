#pragma once

#include <Arduino.h>

namespace accessable {
void processDetectionPayload(char topic[], char payload[], int length);
bool isDetectionFresh(uint32_t now);
}  // namespace accessable
