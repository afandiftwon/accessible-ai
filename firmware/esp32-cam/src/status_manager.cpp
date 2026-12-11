
#include <Arduino.h>
#include "status_manager.h"

namespace StatusManager {

void begin() {
    Serial.begin(115200);
    delay(100);

    Serial.println();
    Serial.println("================================");
    Serial.println("       AccessAble AI");
    Serial.println("       ESP32-CAM Firmware");
    Serial.println("================================");
}

void info(const char* message) {
    Serial.print("[INFO] ");
    Serial.println(message);
}

void warning(const char* message) {
    Serial.print("[WARNING] ");
    Serial.println(message);
}

void error(const char* message) {
    Serial.print("[ERROR] ");
    Serial.println(message);
}

}
