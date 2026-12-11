#include "buzzer_manager.h"

#include "../include/config.h"
#include "../include/system_data.h"
#include "distance_processor.h"

namespace accessable {
namespace {
void setTone(bool enabled) {
  ledcWrite(config::BUZZER_PWM_CHANNEL, enabled ? 128 : 0);
  systemState.buzzer.toneOn = enabled;
}
}  // namespace

void initializeBuzzer() {
  pinMode(config::BUZZER_PIN, OUTPUT);
  ledcSetup(config::BUZZER_PWM_CHANNEL, config::BUZZER_FREQUENCY_HZ,
            config::BUZZER_PWM_RESOLUTION);
  ledcAttachPin(config::BUZZER_PIN, config::BUZZER_PWM_CHANNEL);
  ledcWrite(config::BUZZER_PWM_CHANNEL, 0);
  systemState.buzzer.pattern = BuzzerPattern::OFF;
  systemState.buzzer.toneOn = false;
  systemState.buzzer.phaseAt = millis();
}

void updateBuzzer(uint32_t now) {
  if (!isDistanceFresh(systemState.distance, now)) {
    systemState.buzzer.pattern = BuzzerPattern::OFF;
  } else {
    const float distance = systemState.distance.valueCm;
    switch (systemState.buzzer.pattern) {
      case BuzzerPattern::OFF:
        if (distance <= 5.0f) systemState.buzzer.pattern = BuzzerPattern::CONTINUOUS;
        else if (distance <= 20.0f) systemState.buzzer.pattern = BuzzerPattern::FAST_BEEP;
        else if (distance <= 50.0f) systemState.buzzer.pattern = BuzzerPattern::MEDIUM_BEEP;
        else if (distance <= 100.0f) systemState.buzzer.pattern = BuzzerPattern::SLOW_BEEP;
        break;
      case BuzzerPattern::SLOW_BEEP:
        if (distance > 105.0f) systemState.buzzer.pattern = BuzzerPattern::OFF;
        else if (distance <= 20.0f) systemState.buzzer.pattern = BuzzerPattern::FAST_BEEP;
        else if (distance <= 50.0f) systemState.buzzer.pattern = BuzzerPattern::MEDIUM_BEEP;
        break;
      case BuzzerPattern::MEDIUM_BEEP:
        if (distance > 55.0f) systemState.buzzer.pattern = BuzzerPattern::SLOW_BEEP;
        else if (distance <= 20.0f) systemState.buzzer.pattern = BuzzerPattern::FAST_BEEP;
        break;
      case BuzzerPattern::FAST_BEEP:
        if (distance <= 5.0f) systemState.buzzer.pattern = BuzzerPattern::CONTINUOUS;
        else if (distance > 25.0f) systemState.buzzer.pattern = BuzzerPattern::MEDIUM_BEEP;
        break;
      case BuzzerPattern::CONTINUOUS:
        if (distance > 5.0f) systemState.buzzer.pattern = BuzzerPattern::FAST_BEEP;
        break;
    }
  }

  switch (systemState.buzzer.pattern) {
    case BuzzerPattern::CONTINUOUS:
      setTone(true);
      break;
    case BuzzerPattern::FAST_BEEP:
    case BuzzerPattern::MEDIUM_BEEP:
    case BuzzerPattern::SLOW_BEEP: {
      uint32_t onMs = 400;
      uint32_t offMs = 600;
      if (systemState.buzzer.pattern == BuzzerPattern::MEDIUM_BEEP) {
        onMs = 150;
        offMs = 350;
      } else if (systemState.buzzer.pattern == BuzzerPattern::FAST_BEEP) {
        onMs = 80;
        offMs = 120;
      }
      if (now - systemState.buzzer.phaseAt >=
          (systemState.buzzer.toneOn ? onMs : offMs)) {
        systemState.buzzer.phaseAt = now;
        setTone(!systemState.buzzer.toneOn);
      }
      break;
    }
    case BuzzerPattern::OFF:
    default:
      setTone(false);
      systemState.buzzer.phaseAt = now;
      break;
  }
}

const char* buzzerPatternName() {
  switch (systemState.buzzer.pattern) {
    case BuzzerPattern::SLOW_BEEP: return "slow_beep";
    case BuzzerPattern::MEDIUM_BEEP: return "medium_beep";
    case BuzzerPattern::FAST_BEEP: return "fast_beep";
    case BuzzerPattern::CONTINUOUS: return "continuous";
    case BuzzerPattern::OFF:
    default: return "off";
  }
}

const char* buzzerPatternDisplay() {
  switch (systemState.buzzer.pattern) {
    case BuzzerPattern::SLOW_BEEP: return "LAMBAT";
    case BuzzerPattern::MEDIUM_BEEP: return "SEDANG";
    case BuzzerPattern::FAST_BEEP: return "CEPAT";
    case BuzzerPattern::CONTINUOUS: return "KONTINU";
    case BuzzerPattern::OFF:
    default: return "DIAM";
  }
}
}  // namespace accessable
