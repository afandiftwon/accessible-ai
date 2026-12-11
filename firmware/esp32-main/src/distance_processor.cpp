#include "distance_processor.h"

#include "../include/config.h"

namespace accessable {
namespace {
void sortSamples(float* values, uint8_t count) {
  for (uint8_t i = 0; i < count; ++i) {
    for (uint8_t j = i + 1; j < count; ++j) {
      if (values[j] < values[i]) {
        const float temporary = values[i];
        values[i] = values[j];
        values[j] = temporary;
      }
    }
  }
}
}  // namespace

float medianDistance(DistanceState& distance) {
  if (distance.sampleCount == 0) return NAN;
  float values[5];
  memcpy(values, distance.samples, sizeof(values));
  sortSamples(values, distance.sampleCount);
  return values[distance.sampleCount / 2];
}

void acceptDistanceSample(DistanceState& distance, float measuredCm,
                          uint32_t now) {
  distance.receivedAt = now;
  if (measuredCm < 2.0f || measuredCm > 400.0f) {
    rejectDistance(distance, now);
    return;
  }

  distance.samples[distance.sampleIndex] = measuredCm;
  distance.sampleIndex = (distance.sampleIndex + 1) % 5;
  if (distance.sampleCount < 5) ++distance.sampleCount;

  const float median = medianDistance(distance);
  distance.valueCm = median;
  distance.valid = !isnan(median);
}

void rejectDistance(DistanceState& distance, uint32_t now) {
  distance.receivedAt = now;
  distance.valid = false;
  distance.valueCm = NAN;
}

bool isDistanceFresh(const DistanceState& distance, uint32_t now) {
  return distance.valid &&
         ageWithin(now, distance.receivedAt, config::DISTANCE_MAX_AGE_MS);
}

bool ageWithin(uint32_t now, uint32_t then, uint32_t maximumAge) {
  return static_cast<uint32_t>(now - then) <= maximumAge;
}
}  // namespace accessable
