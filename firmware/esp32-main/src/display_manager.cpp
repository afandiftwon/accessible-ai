#include "display_manager.h"

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

#include "../include/config.h"
#include "../include/system_data.h"
#include "buzzer_manager.h"
#include "detection_receiver.h"
#include "distance_processor.h"

namespace accessable {
namespace {
Adafruit_SSD1306 display(128, 64, &Wire, -1);

const char* detectionArea(float centerX) {
  if (centerX < 0.33f) return "KIRI";
  if (centerX > 0.66f) return "KANAN";
  return "TENGAH";
}
}  // namespace

void initializeDisplay() {
  Wire.begin(config::OLED_SDA, config::OLED_SCL);
  systemState.oledAvailable =
      display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (!systemState.oledAvailable) {
    Serial.println("OLED not found; continuing without display");
  }
}

void updateDisplay(uint32_t now) {
  if (!systemState.oledAvailable) return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("ACCESSABLE AI"));

  display.print(systemState.wifiConnected ? F("WIFI ON ") : F("WIFI OFF "));
  display.println(systemState.mqttConnected ? F("MQTT ON") : F("MQTT OFF"));

  if (!isDetectionFresh(now)) {
    display.println(F("DET: STALE/WAIT"));
  } else if (systemState.detection.valid) {
    display.print(F("OBJ: "));
    display.println(systemState.detection.label);
    display.print(F("CONF: "));
    display.print(systemState.detection.confidence * 100.0f, 0);
    display.print(F("% "));
    display.print(detectionArea(systemState.detection.centerX));
  } else {
    display.println(F("DET: NO OBJECT"));
  }

  display.print(F("DIST: "));
  if (isDistanceFresh(systemState.distance, now)) {
    display.print(systemState.distance.valueCm, 0);
    display.println(F(" CM"));
  } else {
    display.println(F("INVALID"));
  }

  display.print(F("BUZZER: "));
  display.println(buzzerPatternDisplay());
  display.display();
}
}  // namespace accessable
