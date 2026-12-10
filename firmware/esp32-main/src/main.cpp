#include <Arduino.h>
#include <ArduinoJson.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <MQTT.h>
#include <WiFi.h>
#include <Wire.h>

namespace {
constexpr uint8_t OLED_SDA = 21;
constexpr uint8_t OLED_SCL = 22;
constexpr uint8_t TRIG_PIN = 25;
constexpr uint8_t ECHO_PIN = 26;
constexpr uint8_t CAM_RX_PIN = 32;
constexpr uint8_t CAM_TX_PIN = 33;
constexpr uint32_t UART_BAUD = 115200;
constexpr uint32_t SENSOR_INTERVAL_MS = 100;
constexpr uint32_t TELEMETRY_INTERVAL_MS = 1000;
constexpr uint32_t OLED_INTERVAL_MS = 300;
constexpr uint32_t DETECTION_MAX_AGE_MS = 1500;
constexpr uint32_t UART_MAX_LINE = 1024;
constexpr char DEVICE_ID[] = "accessable-001";
constexpr char MQTT_HOST[] = "192.168.1.10";
constexpr uint16_t MQTT_PORT = 1883;
constexpr char MQTT_USERNAME[] = "";
constexpr char MQTT_PASSWORD[] = "";
constexpr char WIFI_SSID[] = "CHANGE_ME";
constexpr char WIFI_PASSWORD[] = "CHANGE_ME";
constexpr char TOPIC_TELEMETRY[] = "accessable/001/telemetry";
constexpr char TOPIC_STATUS[] = "accessable/001/status";
constexpr char TOPIC_EVENTS[] = "accessable/001/events";
constexpr char LWT_OFFLINE[] =
    "{\"device_id\":\"accessable-001\",\"status\":\"offline\",\"uptime_ms\":0}";

Adafruit_SSD1306 display(128, 64, &Wire, -1);
WiFiClient wifiClient;
MQTTClient mqtt(1024, 1024);

struct DetectionState {
  char label[65] = "";
  float confidence = 0.0f;
  float centerX = 0.0f;
  float centerY = 0.0f;
  bool valid = false;
  bool cameraAvailable = false;
  bool inferenceAvailable = false;
  bool sequenceReceived = false;
  uint32_t receivedAt = 0;
  uint32_t sequence = 0;
} detection;

float distanceCm = NAN;
bool distanceValid = false;
uint32_t distanceAt = 0;
bool oledAvailable = false;
uint32_t sequence = 0;
uint32_t lastSensorMs = 0;
uint32_t lastTelemetryMs = 0;
uint32_t lastOledMs = 0;
uint32_t lastWiFiAttemptMs = 0;
uint32_t lastMqttAttemptMs = 0;
uint32_t mqttBackoffMs = 1000;
char uartLine[UART_MAX_LINE + 1];
size_t uartLineLength = 0;
bool discardingUartLine = false;

bool ageWithin(uint32_t now, uint32_t then, uint32_t maximumAge) {
  return static_cast<uint32_t>(now - then) <= maximumAge;
}

const char* obstacleStatus(uint32_t now) {
  if (!distanceValid || !ageWithin(now, distanceAt, 500)) return "UNKNOWN";
  if (distanceCm < 50.0f) return "BAHAYA";
  if (distanceCm <= 100.0f) return "WASPADA";
  return "AMAN";
}

void readDistance(uint32_t now) {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  const unsigned long duration = pulseIn(ECHO_PIN, HIGH, 25000UL);
  distanceAt = now;
  distanceValid = duration != 0;
  if (distanceValid) {
    const float measured = duration * 0.0343f / 2.0f;
    distanceValid = measured >= 2.0f && measured <= 400.0f;
    distanceCm = distanceValid ? measured : NAN;
  } else {
    distanceCm = NAN;
  }
}

void processUartLine() {
  StaticJsonDocument<1536> packet;
  const DeserializationError error = deserializeJson(packet, uartLine, uartLineLength);
  if (error) {
    Serial.printf("Discarded invalid CAM UART JSON: %s\n", error.c_str());
    if (mqtt.connected()) {
      StaticJsonDocument<192> event;
      event["device_id"] = DEVICE_ID;
      event["event"] = "invalid_camera_uart_json";
      event["uptime_ms"] = millis();
      char json[192];
      serializeJson(event, json, sizeof(json));
      mqtt.publish(TOPIC_EVENTS, json, false, 1);
    }
    return;
  }

  const uint32_t incomingSequence = packet["seq"] | 0U;
  if (detection.sequenceReceived && incomingSequence <= detection.sequence) return;
  detection.sequence = incomingSequence;
  detection.sequenceReceived = true;
  detection.receivedAt = millis();
  detection.cameraAvailable = packet["camera"] | (packet["available"] | true);
  detection.inferenceAvailable = packet["available"] | false;
  detection.valid = false;
  detection.label[0] = '\0';

  JsonArrayConst detections = packet["detections"].as<JsonArrayConst>();
  float bestConfidence = -1.0f;
  for (JsonObjectConst item : detections) {
    const char* label = item["label"] | "";
    const float confidence = item["confidence"] | 0.0f;
    const float centerX = item["x"] | item["center_x"] | -1.0f;
    const float centerY = item["y"] | item["center_y"] | -1.0f;
    if (label[0] == '\0' || confidence < 0.0f || confidence > 1.0f ||
        centerX < 0.0f || centerX > 1.0f || centerY < 0.0f || centerY > 1.0f) {
      continue;
    }
    if (confidence > bestConfidence) {
      strlcpy(detection.label, label, sizeof(detection.label));
      detection.confidence = confidence;
      detection.centerX = centerX;
      detection.centerY = centerY;
      bestConfidence = confidence;
      detection.valid = true;
    }
  }
}

void pollCameraUart() {
  while (Serial2.available()) {
    const char value = static_cast<char>(Serial2.read());
    if (value == '\n') {
      if (!discardingUartLine && uartLineLength > 0) {
        uartLine[uartLineLength] = '\0';
        processUartLine();
      }
      uartLineLength = 0;
      discardingUartLine = false;
    } else if (value != '\r') {
      if (uartLineLength < UART_MAX_LINE) {
        uartLine[uartLineLength++] = value;
      } else {
        uartLineLength = 0;
        discardingUartLine = true;
      }
    }
  }
}

void publishStatus(const char* status) {
  if (!mqtt.connected()) return;
  StaticJsonDocument<160> payload;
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
  const bool connected = MQTT_USERNAME[0] != '\0'
                             ? mqtt.connect(DEVICE_ID, MQTT_USERNAME, MQTT_PASSWORD)
                             : mqtt.connect(DEVICE_ID);
  if (connected) {
    mqttBackoffMs = 1000;
    publishStatus("online");
  } else {
    mqttBackoffMs = min<uint32_t>(mqttBackoffMs * 2, 30000);
  }
}

void publishTelemetry(uint32_t now) {
  if (!mqtt.connected()) return;
  const bool detectionFresh =
      detection.inferenceAvailable && ageWithin(now, detection.receivedAt, DETECTION_MAX_AGE_MS);
  const bool cameraFresh =
      detection.cameraAvailable && ageWithin(now, detection.receivedAt, DETECTION_MAX_AGE_MS);
  const bool detectionValid = detection.valid && detectionFresh;
  const bool sensorFresh = distanceValid && ageWithin(now, distanceAt, 500);

  StaticJsonDocument<768> payload;
  payload["device_id"] = DEVICE_ID;
  payload["sequence"] = sequence++;
  payload["timestamp"] = nullptr;
  payload["uptime_ms"] = now;

  JsonObject detectionJson = payload["detection"].to<JsonObject>();
  detectionJson["label"] = detectionValid ? detection.label : "";
  detectionJson["confidence"] = detectionValid ? detection.confidence : 0.0f;
  detectionJson["center_x"] = detectionValid ? detection.centerX : 0.0f;
  detectionJson["center_y"] = detectionValid ? detection.centerY : 0.0f;
  detectionJson["valid"] = detectionValid;

  JsonObject distanceJson = payload["distance"].to<JsonObject>();
  if (sensorFresh) distanceJson["value_cm"] = distanceCm;
  else distanceJson["value_cm"] = nullptr;
  distanceJson["valid"] = sensorFresh;

  JsonObject obstacleJson = payload["obstacle"].to<JsonObject>();
  obstacleJson["status"] = obstacleStatus(now);

  JsonObject systemJson = payload["system"].to<JsonObject>();
  systemJson["wifi"] = WiFi.status() == WL_CONNECTED;
  systemJson["mqtt"] = mqtt.connected();
  systemJson["camera"] = cameraFresh;
  systemJson["ultrasonic"] = sensorFresh;

  char buffer[768];
  const size_t length = serializeJson(payload, buffer, sizeof(buffer));
  if (!mqtt.publish(TOPIC_TELEMETRY, buffer, static_cast<int>(length), false, 0)) {
    Serial.println("MQTT telemetry publish failed");
  }
}

void updateOled(uint32_t now) {
  if (!oledAvailable) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("ACCESSABLE AI"));
  display.println(F("----------------"));

  if (!detection.cameraAvailable || !ageWithin(now, detection.receivedAt, DETECTION_MAX_AGE_MS) ||
      !detection.inferenceAvailable) {
    display.println(F("AI: UNAVAILABLE"));
  } else if (detection.valid) {
    display.print(F("OBJECT: "));
    display.println(detection.label);
    display.print(F("CONF  : "));
    display.print(detection.confidence * 100.0f, 0);
    display.println(F("%"));
  } else {
    display.println(F("NO OBJECT DETECTED"));
  }

  display.print(F("DIST  : "));
  if (distanceValid && ageWithin(now, distanceAt, 500)) {
    display.print(distanceCm, 0);
    display.println(F(" CM"));
  } else {
    display.println(F("INVALID"));
  }
  display.print(F("STATUS: "));
  display.println(obstacleStatus(now));
  display.display();
}
}  // namespace

void setup() {
  Serial.begin(115200);
  Serial2.begin(UART_BAUD, SERIAL_8N1, CAM_RX_PIN, CAM_TX_PIN);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  Wire.begin(OLED_SDA, OLED_SCL);
  oledAvailable = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (!oledAvailable) Serial.println("OLED not found; continuing without display");

  WiFi.mode(WIFI_STA);
  mqtt.begin(MQTT_HOST, MQTT_PORT, wifiClient);
  mqtt.setWill(TOPIC_STATUS, LWT_OFFLINE, true, 1);
  mqtt.setKeepAlive(30);
  mqtt.setTimeout(250);
  connectWiFi(millis());
}

void loop() {
  const uint32_t now = millis();
  pollCameraUart();
  connectWiFi(now);
  connectMqtt(now);
  mqtt.loop();

  if (now - lastSensorMs >= SENSOR_INTERVAL_MS) {
    lastSensorMs = now;
    readDistance(now);
  }
  if (now - lastTelemetryMs >= TELEMETRY_INTERVAL_MS) {
    lastTelemetryMs = now;
    publishTelemetry(now);
  }
  if (now - lastOledMs >= OLED_INTERVAL_MS) {
    lastOledMs = now;
    updateOled(now);
  }
}
