#pragma once

#include <Arduino.h>

namespace accessable {
enum class BuzzerPattern : uint8_t {
  OFF,
  SLOW_BEEP,
  MEDIUM_BEEP,
  FAST_BEEP,
  CONTINUOUS
};

struct DetectionState {
  bool valid = false;
  bool sequenceReceived = false;
  uint32_t sequence = 0;
  uint32_t receivedAt = 0;
  char label[32] = "";
  char description[96] = "";
  float confidence = 0.0f;
  float centerX = 0.5f;
  float centerY = 0.5f;
};

struct DistanceState {
  float valueCm = NAN;
  bool valid = false;
  uint32_t receivedAt = 0;
  float samples[5] = {};
  uint8_t sampleCount = 0;
  uint8_t sampleIndex = 0;
};

struct BuzzerState {
  BuzzerPattern pattern = BuzzerPattern::OFF;
  bool toneOn = false;
  uint32_t phaseAt = 0;
};

struct SystemState {
  DetectionState detection;
  DistanceState distance;
  BuzzerState buzzer;
  bool oledAvailable = false;
  bool wifiConnected = false;
  bool mqttConnected = false;
  uint32_t telemetrySequence = 0;
};

extern SystemState systemState;

bool ageWithin(uint32_t now, uint32_t then, uint32_t maximumAge);
}  // namespace accessable
