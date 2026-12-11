#pragma once

#include "../include/system_data.h"

namespace accessable {
float medianDistance(DistanceState& distance);
void acceptDistanceSample(DistanceState& distance, float measuredCm,
                          uint32_t now);
void rejectDistance(DistanceState& distance, uint32_t now);
bool isDistanceFresh(const DistanceState& distance, uint32_t now);
}  // namespace accessable
