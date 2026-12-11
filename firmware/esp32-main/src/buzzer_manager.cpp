#include "buzzer_manager.h"

#include "config.h"
#include "system_data.h"
#include "distance_processor.h"

namespace accessable {
namespace {

constexpr uint8_t kBuzzerDutyOn = 128;
constexpr uint8_t kBuzzerDutyOff = 0;

void setTone(bool enabled) {
  if (enabled) {
    ledcWriteTone(config::BUZZER_PWM_CHANNEL, config::BUZZER_FREQUENCY_HZ);
    ledcWrite(config::BUZZER_PWM_CHANNEL, kBuzzerDutyOn);
  } else {
    ledcWriteTone(config::BUZZER_PWM_CHANNEL, 0);
    ledcWrite(config::BUZZER_PWM_CHANNEL, kBuzzerDutyOff);
  }
  systemState.buzzer.toneOn = enabled;
}

BuzzerPattern evaluatePattern(BuzzerPattern current, float distance) {
  switch (current) {
    case BuzzerPattern::OFF:
      if (distance <= 5.0f) return BuzzerPattern::CONTINUOUS;
      if (distance <= 20.0f) return BuzzerPattern::FAST_BEEP;
      if (distance <= 50.0f) return BuzzerPattern::MEDIUM_BEEP;
      if (distance <= 100.0f) return BuzzerPattern::SLOW_BEEP;
      return BuzzerPattern::OFF;

    case BuzzerPattern::SLOW_BEEP:
      if (distance > 105.0f) return BuzzerPattern::OFF;
      if (distance <= 20.0f) return BuzzerPattern::FAST_BEEP;
      if (distance <= 50.0f) return BuzzerPattern::MEDIUM_BEEP;
      return BuzzerPattern::SLOW_BEEP;

    case BuzzerPattern::MEDIUM_BEEP:
      if (distance > 55.0f) return BuzzerPattern::SLOW_BEEP;
      if (distance <= 20.0f) return BuzzerPattern::FAST_BEEP;
      return BuzzerPattern::MEDIUM_BEEP;

    case BuzzerPattern::FAST_BEEP:
      if (distance <= 5.0f) return BuzzerPattern::CONTINUOUS;
      if (distance > 25.0f) return BuzzerPattern::MEDIUM_BEEP;
      return BuzzerPattern::FAST_BEEP;

    case BuzzerPattern::CONTINUOUS:
    default:
      if (distance > 25.0f) return BuzzerPattern::MEDIUM_BEEP;
      if (distance > 5.0f) return BuzzerPattern::FAST_BEEP;
      return BuzzerPattern::CONTINUOUS;
  }
}

}  // namespace

void initializeBuzzer() {
  ledcSetup(config::BUZZER_PWM_CHANNEL, config::BUZZER_FREQUENCY_HZ,
            config::BUZZER_PWM_RESOLUTION);
  ledcAttachPin(config::BUZZER_PIN, config::BUZZER_PWM_CHANNEL);
  ledcWrite(config::BUZZER_PWM_CHANNEL, kBuzzerDutyOff);

  systemState.buzzer.pattern = BuzzerPattern::OFF;
  systemState.buzzer.toneOn = false;
  systemState.buzzer.phaseAt = millis();
}

void updateBuzzer(uint32_t now) {
  const BuzzerPattern prevPattern = systemState.buzzer.pattern;
  BuzzerPattern nextPattern = BuzzerPattern::OFF;

  if (isDistanceFresh(systemState.distance, now)) {
    nextPattern = evaluatePattern(prevPattern, systemState.distance.valueCm);
  }

  if (nextPattern != prevPattern) {
    systemState.buzzer.pattern = nextPattern;
    systemState.buzzer.phaseAt = now;
    if (nextPattern == BuzzerPattern::CONTINUOUS) {
      setTone(true);
    } else if (nextPattern == BuzzerPattern::OFF) {
      setTone(false);
    } else {
      // Mulai fase bunyi segera saat masuk pola beep baru
      setTone(true);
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

      const uint32_t elapsed = now - systemState.buzzer.phaseAt;
      const uint32_t targetMs = systemState.buzzer.toneOn ? onMs : offMs;
      if (elapsed >= targetMs) {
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
    case BuzzerPattern::SLOW_BEEP:
      return "slow_beep";
    case BuzzerPattern::MEDIUM_BEEP:
      return "medium_beep";
    case BuzzerPattern::FAST_BEEP:
      return "fast_beep";
    case BuzzerPattern::CONTINUOUS:
      return "continuous";
    case BuzzerPattern::OFF:
    default:
      return "off";
  }
}

const char* buzzerPatternDisplay() {
  switch (systemState.buzzer.pattern) {
    case BuzzerPattern::SLOW_BEEP:
      return "LAMBAT";
    case BuzzerPattern::MEDIUM_BEEP:
      return "SEDANG";
    case BuzzerPattern::FAST_BEEP:
      return "CEPAT";
    case BuzzerPattern::CONTINUOUS:
      return "KONTINU";
    case BuzzerPattern::OFF:
    default:
      return "DIAM";
  }
}

}  // namespace accessable