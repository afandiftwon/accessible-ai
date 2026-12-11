<<<<<<< HEAD
// include/system_data.h
#pragma once
#include <Arduino.h>

enum BuzzerPattern {
    BUZZER_SILENT = 0,
    BUZZER_SLOW_BEEP,
    BUZZER_FAST_BEEP,
    BUZZER_VERY_FAST_OR_CONTINUOUS
};

struct DetectionState {
    String label = "Tidak ada";
    String description = "Menunggu deteksi...";
    float confidence = 0.0f;
    uint32_t lastSequence = 0;
    unsigned long receivedMillis = 0;
    bool hasValidDetection = false;
    bool isStale = true;
};

struct TelemetryState {
    float distanceCm = -1.0f;
    bool distanceValid = false;
    BuzzerPattern buzzerPattern = BUZZER_SILENT;
    uint32_t sequence = 0;
};
=======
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
>>>>>>> b0185e8 (ini firmware esp32-main)
