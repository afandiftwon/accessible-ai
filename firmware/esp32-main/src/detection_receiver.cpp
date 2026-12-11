#include "detection_receiver.h"

#include <ArduinoJson.h>

#include "../include/config.h"
#include "../include/system_data.h"
#include "mqtt_manager.h"

namespace accessable {
namespace {
const char* bboxArea(float centerX) {
  if (centerX < 0.33f) return "kiri";
  if (centerX > 0.66f) return "kanan";
  return "tengah";
}
}  // namespace

bool isDetectionFresh(uint32_t now) {
  return systemState.detection.sequenceReceived &&
         ageWithin(now, systemState.detection.receivedAt,
                   config::DETECTION_MAX_AGE_MS);
}

void processDetectionPayload(char topic[], char payload[], int length) {
  if (strcmp(topic, config::TOPIC_DETECTION) != 0) return;

  StaticJsonDocument<2048> packet;
  const DeserializationError error = deserializeJson(packet, payload, length);
  if (error) {
    publishEvent("invalid_detection_json");
    return;
  }

  const char* packetDevice = packet["device_id"] | "";
  if (strcmp(packetDevice, config::DEVICE_ID) != 0 ||
      !packet["sequence"].is<uint32_t>() ||
      !packet["detections"].is<JsonArray>() ||
      !packet["status"].is<const char*>()) {
    publishEvent("invalid_detection_payload");
    return;
  }

  const uint32_t incomingSequence = packet["sequence"].as<uint32_t>();
  if (systemState.detection.sequenceReceived &&
      incomingSequence <= systemState.detection.sequence) {
    publishEvent("duplicate_detection_sequence");
    return;
  }

  systemState.detection.sequenceReceived = true;
  systemState.detection.sequence = incomingSequence;
  systemState.detection.receivedAt = millis();
  systemState.detection.valid = false;
  systemState.detection.label[0] = '\0';
  systemState.detection.description[0] = '\0';
  systemState.detection.confidence = 0.0f;
  systemState.detection.centerX = 0.5f;
  systemState.detection.centerY = 0.5f;

  if (!packet["status"].as<String>().equalsIgnoreCase("success")) {
    publishEvent("detection_status_error");
    return;
  }

  const uint32_t frameWidth = packet["frame"]["width"] | 320U;
  const uint32_t frameHeight = packet["frame"]["height"] | 320U;
  float bestConfidence = -1.0f;
  JsonArrayConst detections = packet["detections"].as<JsonArrayConst>();
  for (JsonObjectConst item : detections) {
    const char* label = item["label"] | "";
    const float confidence = item["confidence"] | 0.0f;
    if (confidence < 0.50f || confidence > 1.0f) continue;
    if (strcmp(label, "Mobil") != 0 &&
        strcmp(label, "Motor") != 0 &&
        strcmp(label, "Orang") != 0) {
      continue;
    }

    if (confidence > bestConfidence) {
      strlcpy(systemState.detection.label, label,
              sizeof(systemState.detection.label));
      systemState.detection.confidence = confidence;

      JsonArrayConst bbox = item["bbox"].as<JsonArrayConst>();
      if (bbox.size() == 4) {
        const float x1 = bbox[0] | 0.0f;
        const float y1 = bbox[1] | 0.0f;
        const float x2 = bbox[2] | static_cast<float>(frameWidth);
        const float y2 = bbox[3] | static_cast<float>(frameHeight);
        systemState.detection.centerX =
            ((x1 + x2) / 2.0f) / static_cast<float>(frameWidth);
        systemState.detection.centerY =
            ((y1 + y2) / 2.0f) / static_cast<float>(frameHeight);
      }
      systemState.detection.centerX =
          constrain(systemState.detection.centerX, 0.0f, 1.0f);
      systemState.detection.centerY =
          constrain(systemState.detection.centerY, 0.0f, 1.0f);

      if (item["description"].is<const char*>()) {
        strlcpy(systemState.detection.description,
                item["description"],
                sizeof(systemState.detection.description));
      } else {
        snprintf(systemState.detection.description,
                 sizeof(systemState.detection.description),
                 "%s terdeteksi di area %s kamera.",
                 label, bboxArea(systemState.detection.centerX));
      }
      bestConfidence = confidence;
      systemState.detection.valid = true;
    }
  }
}
}  // namespace accessable
