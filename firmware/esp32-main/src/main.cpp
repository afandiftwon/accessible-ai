
#include <Arduino.h>
<<<<<<< HEAD
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

namespace {
    constexpr uint8_t TRIG_PIN = 13;
    constexpr uint8_t ECHO_PIN = 12;

    constexpr uint8_t SDA_PIN = 32;
    constexpr uint8_t SCL_PIN = 33;

    constexpr uint32_t SERIAL_BAUD = 115200;
    constexpr uint32_t SENSOR_INTERVAL_MS = 60;
    constexpr uint32_t ECHO_TIMEOUT_US = 25000;

    constexpr uint8_t SCREEN_WIDTH = 128;
    constexpr uint8_t SCREEN_HEIGHT = 64;
    constexpr uint8_t OLED_ADDRESS = 0x3C;

    Adafruit_SSD1306 display(
        SCREEN_WIDTH,
        SCREEN_HEIGHT,
        &Wire,
        -1
    );

    float distanceCm = NAN;
    bool distanceValid = false;

    uint32_t lastSensorMs = 0;

    bool readDistance() {
        digitalWrite(TRIG_PIN, LOW);
        delayMicroseconds(2);

        digitalWrite(TRIG_PIN, HIGH);
        delayMicroseconds(10);

        digitalWrite(TRIG_PIN, LOW);

        unsigned long duration = pulseIn(
            ECHO_PIN,
            HIGH,
            ECHO_TIMEOUT_US
        );

        if (duration == 0) {
            distanceValid = false;
            distanceCm = NAN;
            return false;
        }

        float measured = duration * 0.0343f / 2.0f;

        if (measured < 2.0f || measured > 400.0f) {
            distanceValid = false;
            distanceCm = NAN;
            return false;
        }

        distanceValid = true;
        distanceCm = measured;

        return true;
    }

    void updateOLED() {
        display.clearDisplay();

        display.setTextColor(SSD1306_WHITE);
        display.setTextSize(1);

        display.setCursor(0, 0);
        display.println("ACCESSABLE AI");

        display.drawLine(
            0, 12, 128, 12,
            SSD1306_WHITE
        );

        display.setCursor(0, 20);
        display.println("HC-SR04 DISTANCE");

        display.setTextSize(2);
        display.setCursor(0, 35);

        if (distanceValid) {
            display.print(distanceCm, 1);

            display.setTextSize(1);
            display.print(" cm");
        } else {
            display.print("INVALID");
        }

        display.setTextSize(1);
        display.setCursor(0, 55);

        display.println(
            distanceValid
                ? "Sensor: ONLINE"
                : "Sensor: CHECK"
        );

        display.display();
    }
}

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(500);

    Serial.println();
    Serial.println("ACCESSABLE AI");
    Serial.println("ESP32 INITIALIZING...");

    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);

    digitalWrite(TRIG_PIN, LOW);

    Serial.println("STARTING I2C...");

    Wire.begin(SDA_PIN, SCL_PIN);
    Wire.setClock(100000);

    Serial.println("INITIALIZING OLED...");

    if (!display.begin(
        SSD1306_SWITCHCAPVCC,
        OLED_ADDRESS
    )) {
        Serial.println("ERROR: OLED INITIALIZATION FAILED!");

        while (true) {
            delay(1000);
        }
    }

    Serial.println("OLED INITIALIZED!");

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(2);
    display.setCursor(0, 0);
    display.println("ACCESSABLE");
    display.println("AI");
    display.display();

    Serial.println("HC-SR04 INITIALIZED");
    Serial.println("------------------------");
}

void loop() {
    uint32_t now = millis();

    if (now - lastSensorMs >= SENSOR_INTERVAL_MS) {
        lastSensorMs = now;

        readDistance();
        updateOLED();
    }
=======

#include "../include/config.h"
#include "../include/system_data.h"
#include "buzzer_manager.h"
#include "display_manager.h"
#include "mqtt_manager.h"
#include "system_monitor.h"
#include "ultrasonic_manager.h"
#include "wifi_manager.h"

namespace {
uint32_t lastSensorMs = 0;
uint32_t lastTelemetryMs = 0;
uint32_t lastOledMs = 0;
}  // namespace

void setup() {
  Serial.begin(115200);
  accessable::initializeSystemMonitor();
  accessable::initializeUltrasonic();
  accessable::initializeBuzzer();
  accessable::initializeDisplay();
  accessable::initializeWiFi();
  accessable::initializeMqtt();
}

void loop() {
  const uint32_t now = millis();

  accessable::updateWiFi(now);
  accessable::updateMqtt(now);
  accessable::mqttLoop();
  accessable::updateSystemMonitor(now);

  if (now - lastSensorMs >= accessable::config::SENSOR_INTERVAL_MS) {
    lastSensorMs = now;
    accessable::readUltrasonic(now);
  }
  accessable::updateBuzzer(now);

  if (now - lastTelemetryMs >= accessable::config::TELEMETRY_INTERVAL_MS) {
    lastTelemetryMs = now;
    accessable::publishTelemetry(now);
  }
  if (now - lastOledMs >= accessable::config::OLED_INTERVAL_MS) {
    lastOledMs = now;
    accessable::updateDisplay(now);
  }
>>>>>>> b0185e8 (ini firmware esp32-main)
}
