#include "ultrasonic_manager.h"

#include "../include/config.h"
#include "../include/system_data.h"
#include "distance_processor.h"

namespace accessable {
void initializeUltrasonic() {
  pinMode(config::TRIG_PIN, OUTPUT);
  pinMode(config::ECHO_PIN, INPUT);
  digitalWrite(config::TRIG_PIN, LOW);
}

void readUltrasonic(uint32_t now) {
  digitalWrite(config::TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(config::TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(config::TRIG_PIN, LOW);

  const unsigned long duration =
      pulseIn(config::ECHO_PIN, HIGH, 25000UL);
  if (duration == 0) {
    rejectDistance(systemState.distance, now);
    return;
  }

  const float measuredCm = duration * 0.0343f / 2.0f;
  acceptDistanceSample(systemState.distance, measuredCm, now);
}
}  // namespace accessable
