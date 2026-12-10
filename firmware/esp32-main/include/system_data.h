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