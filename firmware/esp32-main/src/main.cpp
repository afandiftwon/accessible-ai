#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <MQTT.h>         // 256dpi/arduino-mqtt (mendukung QoS & setWill)
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ArduinoJson.h>
#include <math.h>
#include <string.h>

namespace {
  constexpr uint8_t OLED_SDA = 21;
  constexpr uint8_t OLED_SCL = 22;
  constexpr uint8_t TRIG_PIN = 25;
  constexpr uint8_t ECHO_PIN = 26;
  constexpr uint8_t BUZZER_PIN = 27;

  constexpr uint32_t SERIAL_BAUD = 115200;
  constexpr uint32_t SENSOR_INTERVAL_MS = 100;
  constexpr uint32_t TELEMETRY_INTERVAL_MS = 1000;
  constexpr uint32_t OLED_INTERVAL_MS = 300;
  constexpr uint32_t DETECTION_MAX_AGE_MS = 1500; // Baseline awal; kalibrasi pasca-uji lapangan
  constexpr float HYSTERESIS_CM = 2.0f;

  constexpr char DEVICE_ID[] = "accessable-001";
  constexpr char MQTT_HOST[] = "xxxx.s1.eu.hivemq.cloud";
  constexpr uint16_t MQTT_PORT = 8883;
  constexpr char MQTT_USERNAME[] = "CHANGE_ME";
  constexpr char MQTT_PASSWORD[] = "CHANGE_ME";

  constexpr char WIFI_SSID[] = "CHANGE_ME";
  constexpr char WIFI_PASSWORD[] = "CHANGE_ME";

  constexpr char TOPIC_DETECTION[] = "accessable-001/detection";
  constexpr char TOPIC_TELEMETRY[] = "accessable-001/telemetry";
  constexpr char TOPIC_STATUS[] = "accessable-001/status";
  constexpr char TOPIC_EVENTS[] = "accessable-001/events";

  constexpr char LWT_OFFLINE[] =
      "{\"device_id\":\"accessable-001\",\"status\":\"offline\",\"timestamp\":null,\"uptime_ms\":0}";

  enum BuzzerPattern {
    BUZZER_SILENT = 0,
    BUZZER_SLOW_BEEP,
    BUZZER_FAST_BEEP,
    BUZZER_RAPID_OR_CONTINUOUS
  };

  Adafruit_SSD1306 display(128, 64, &Wire, -1);
  WiFiClientSecure netClient;
  MQTTClient mqtt(1024, 1024);

  struct DetectionState {
    char label[33] = "";
    char description[97] = "";
    float confidence = 0.0f;
    bool valid = false;
    bool hasAnyDetection = false;
    bool sequenceReceived = false;
    uint32_t receivedAt = 0;
    uint32_t sequence = 0;
  } detection;

  float distanceCm = NAN;
  bool distanceValid = false;
  uint32_t distanceAt = 0;
  BuzzerPattern buzzerPattern = BUZZER_SILENT;
  uint32_t lastBuzzerToggleMs = 0;
  bool buzzerToneState = false;

  bool oledAvailable = false;
  uint32_t sequence = 0;
  uint32_t lastSensorMs = 0;
  uint32_t lastTelemetryMs = 0;
  uint32_t lastOledMs = 0;
  uint32_t lastWiFiAttemptMs = 0;
  uint32_t lastMqttAttemptMs = 0;
  uint32_t mqttBackoffMs = 1000;

  bool ageWithin(uint32_t now, uint32_t then, uint32_t maximumAge) {
    return static_cast<uint32_t>(now - then) <= maximumAge;
  }

  BuzzerPattern computeBuzzerPattern(float cm, bool valid, BuzzerPattern current) {
    if (!valid || isnan(cm)) return BUZZER_SILENT;
    if (cm > 100.0f + HYSTERESIS_CM) return BUZZER_SILENT;
    if (cm > 50.0f + HYSTERESIS_CM && cm <= 100.0f - HYSTERESIS_CM) return BUZZER_SLOW_BEEP;
    if (cm > 20.0f + HYSTERESIS_CM && cm <= 50.0f - HYSTERESIS_CM) return BUZZER_FAST_BEEP;
    if (cm <= 20.0f - HYSTERESIS_CM) return BUZZER_RAPID_OR_CONTINUOUS;
    return current;
  }

  const char* buzzerPatternName(BuzzerPattern pattern) {
    switch (pattern) {
      case BUZZER_SLOW_BEEP:
        return "slow_beep";
      case BUZZER_FAST_BEEP:
        return "fast_beep";
      case BUZZER_RAPID_OR_CONTINUOUS:
        return "rapid_beep";
      case BUZZER_SILENT:
      default:
        return "silent";
    }
  }

  void updateBuzzer(uint32_t now) {
    if (buzzerPattern == BUZZER_SILENT) {
      noTone(BUZZER_PIN);
      buzzerToneState = false;
      return;
    }

    if (buzzerPattern == BUZZER_RAPID_OR_CONTINUOUS) {
      tone(BUZZER_PIN, 2400);
      buzzerToneState = true;
      return;
    }

    const uint32_t interval = (buzzerPattern == BUZZER_SLOW_BEEP) ? 700U : 200U;
    if (now - lastBuzzerToggleMs >= interval) {
      lastBuzzerToggleMs = now;
      buzzerToneState = !buzzerToneState;
      if (buzzerToneState) {
        tone(BUZZER_PIN, (buzzerPattern == BUZZER_SLOW_BEEP) ? 1800U : 2200U, 80);
      } else {
        noTone(BUZZER_PIN);
      }
    }
  }

  void readDistance(uint32_t now) {
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);

    const unsigned long duration = pulseIn(ECHO_PIN, HIGH, 25000UL);
    distanceAt = now;
    if (duration == 0) {
      distanceValid = false;
      distanceCm = NAN;
      buzzerPattern = BUZZER_SILENT;
      return;
    }

    const float measured = duration * 0.0343f / 2.0f;
    if (measured < 2.0f || measured > 400.0f) {
      distanceValid = false;
      distanceCm = NAN;
      buzzerPattern = BUZZER_SILENT;
      return;
    }

    distanceValid = true;
    distanceCm = measured;
    buzzerPattern = computeBuzzerPattern(distanceCm, distanceValid, buzzerPattern);
  }

  void publishEvent(const char* eventName) {
    if (!mqtt.connected()) return;
    JsonDocument event;
    event["device_id"] = DEVICE_ID;
    event["event"] = eventName;
    event["timestamp"] = nullptr;
    event["uptime_ms"] = millis();
    char json[192];
    serializeJson(event, json, sizeof(json));
    mqtt.publish(TOPIC_EVENTS, json, false, 1);
  }

  void onMqttMessage(String& topic, String& payload) {
    if (topic != TOPIC_DETECTION) return;

    JsonDocument doc;
    const DeserializationError error = deserializeJson(doc, payload);
    if (error) {
      Serial.printf("Discarded invalid detection JSON: %s\n", error.c_str());
      publishEvent("invalid_detection_json");
      return;
    }

    const char* devId = doc["device_id"] | "";
    const uint32_t incomingSeq = doc["sequence"] | 0U;
    const char* status = doc["status"] | "";
    if (strcmp(devId, DEVICE_ID) != 0 || strcmp(status, "success") != 0) return;
    if (detection.sequenceReceived && incomingSeq <= detection.sequence) return;

    detection.sequence = incomingSeq;
    detection.sequenceReceived = true;
    detection.receivedAt = millis();
    detection.valid = false;
    detection.hasAnyDetection = false;
    detection.label[0] = '\0';
    detection.description[0] = '\0';
    detection.confidence = 0.0f;

    JsonArrayConst items = doc["detections"].as<JsonArrayConst>();
    if (items.isNull() || items.size() == 0) {
      detection.valid = true;
      return;
    }

    float bestConf = -1.0f;
    for (JsonObjectConst item : items) {
      const char* label = item["label"] | "";
      const float conf = item["confidence"] | 0.0f;
      const char* desc = item["description"] | "";
      if (label[0] == '\0' || conf < 0.0f || conf > 1.0f) continue;
      if (conf > bestConf) {
        bestConf = conf;
        strlcpy(detection.label, label, sizeof(detection.label));
        strlcpy(detection.description, desc, sizeof(detection.description));
        detection.confidence = conf;
        detection.hasAnyDetection = true;
        detection.valid = true;
      }
    }
  }

  void publishStatus(const char* status) {
    if (!mqtt.connected()) return;
    JsonDocument payload;
    payload["device_id"] = DEVICE_ID;
    payload["status"] = status;
    payload["timestamp"] = nullptr;
    payload["uptime_ms"] = millis();
    char json[192];
    serializeJson(payload, json, sizeof(json));
    if (!mqtt.publish(TOPIC_STATUS, json, true, 1)) {
      Serial.println("MQTT status publish failed");
    }
  }

  void connectWiFi(uint32_t now) {
    if (WiFi.status() == WL_CONNECTED ||
        (now - lastWiFiAttemptMs < 5000 && lastWiFiAttemptMs != 0)) {
      return;
    }
    lastWiFiAttemptMs = now;
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }

  void connectMqtt(uint32_t now) {
    if (mqtt.connected() || WiFi.status() != WL_CONNECTED ||
        now - lastMqttAttemptMs < mqttBackoffMs) {
      return;
    }
    lastMqttAttemptMs = now;
    mqtt.setWill(TOPIC_STATUS, LWT_OFFLINE, true, 1);
    const String clientId = String(DEVICE_ID) + "-mcu-" + String(random(1000, 9999));
    const bool connected = MQTT_USERNAME[0] != '\0'
        ? mqtt.connect(clientId.c_str(), MQTT_USERNAME, MQTT_PASSWORD)
        : mqtt.connect(clientId.c_str());

    if (connected) {
      mqttBackoffMs = 1000;
      mqtt.subscribe(TOPIC_DETECTION, 1);
      publishStatus("online");
    } else {
      mqttBackoffMs = min<uint32_t>(mqttBackoffMs * 2, 30000);
    }
  }

  void publishTelemetry(uint32_t now) {
    if (!mqtt.connected()) return;
    const bool sensorFresh = distanceValid && ageWithin(now, distanceAt, 500);

    JsonDocument payload;
    payload["device_id"] = DEVICE_ID;
    payload["sequence"] = sequence++;
    payload["timestamp"] = nullptr;
    payload["uptime_ms"] = now;

    JsonObject distanceJson = payload["distance"].to<JsonObject>();
    if (sensorFresh) {
      distanceJson["value_cm"] = distanceCm;
    } else {
      distanceJson["value_cm"] = nullptr;
    }
    distanceJson["valid"] = sensorFresh;

    JsonObject buzzerJson = payload["buzzer"].to<JsonObject>();
    buzzerJson["state"] = (buzzerPattern == BUZZER_SILENT) ? "idle" : "active";
    buzzerJson["pattern"] = buzzerPatternName(buzzerPattern);

    JsonObject systemJson = payload["system"].to<JsonObject>();
    systemJson["wifi"] = WiFi.status() == WL_CONNECTED;
    systemJson["mqtt"] = mqtt.connected();
    systemJson["ultrasonic"] = sensorFresh;
    systemJson["oled"] = oledAvailable;
    systemJson["buzzer"] = true;

    char buffer[512];
    const size_t length = serializeJson(payload, buffer, sizeof(buffer));
    if (!mqtt.publish(TOPIC_TELEMETRY, buffer, static_cast<int>(length), false, 0)) {
      Serial.println("MQTT telemetry publish failed");
    }
  }

  void updateOled(uint32_t now) {
    if (!oledAvailable) return;
    const bool detectionFresh =
        detection.valid && ageWithin(now, detection.receivedAt, DETECTION_MAX_AGE_MS);
    const bool sensorFresh = distanceValid && ageWithin(now, distanceAt, 500);

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println(F("ACCESSABLE AI"));
    display.println(F("----------------"));

    if (!detection.sequenceReceived) {
      display.println(F("AI: WAITING..."));
    } else if (!detectionFresh) {
      display.println(F("AI: STALE"));
    } else if (detection.hasAnyDetection) {
      display.print(F("OBJ : "));
      display.println(detection.label);
      display.print(F("CONF: "));
      display.print(detection.confidence * 100.0f, 0);
      display.println(F("%"));
    } else {
      display.println(F("NO OBJECT DETECTED"));
    }

    display.print(F("DIST: "));
    if (sensorFresh) {
      display.print(distanceCm, 1);
      display.println(F(" CM"));
    } else {
      display.println(F("INVALID"));
    }

    display.print(F("BUZ : "));
    display.println(buzzerPatternName(buzzerPattern));
    display.display();
  }
}  // namespace

void setup() {
  Serial.begin(SERIAL_BAUD);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  noTone(BUZZER_PIN);

  Wire.begin(OLED_SDA, OLED_SCL);
  oledAvailable = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (!oledAvailable) {
    oledAvailable = display.begin(SSD1306_SWITCHCAPVCC, 0x3D);
  }

  netClient.setInsecure(); // Ganti dengan setCACert(...) untuk verifikasi CA penuh
  mqtt.begin(MQTT_HOST, MQTT_PORT, netClient);
  mqtt.onMessage(onMqttMessage);
}

void loop() {
  const uint32_t now = millis();

  connectWiFi(now);
  connectMqtt(now);
  mqtt.loop();

  if (now - lastSensorMs >= SENSOR_INTERVAL_MS) {
    lastSensorMs = now;
    readDistance(now);
  }

  updateBuzzer(now);

  if (now - lastOledMs >= OLED_INTERVAL_MS) {
    lastOledMs = now;
    updateOled(now);
  }

  if (now - lastTelemetryMs >= TELEMETRY_INTERVAL_MS) {
    lastTelemetryMs = now;
    publishTelemetry(now);
  }
}