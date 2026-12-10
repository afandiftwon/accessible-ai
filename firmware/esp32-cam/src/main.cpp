#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_camera.h>
#include <img_converters.h>

#if __has_include(<model_inferencing.h>)
#include <model_inferencing.h>
#define ACCESSABLE_HAS_FOMO 1
#else
#define ACCESSABLE_HAS_FOMO 0
#endif

#if ACCESSABLE_HAS_FOMO && EI_CLASSIFIER_OBJECT_DETECTION != 1
#error "AccessAble AI requires an Edge Impulse object detection (FOMO) model"
#endif

namespace {
constexpr int CAM_UART_RX = 14;
constexpr int CAM_UART_TX = 13;
constexpr uint32_t UART_BAUD = 115200;
constexpr uint32_t INFERENCE_INTERVAL_MS = 1000;
constexpr uint32_t CAMERA_FRAME_WIDTH = 320;
constexpr uint32_t CAMERA_FRAME_HEIGHT = 240;
constexpr float CONFIDENCE_THRESHOLD = 0.50f;
constexpr uint32_t MAX_UART_DETECTIONS = 6;
constexpr char WIFI_SSID[] = "CHANGE_ME";
constexpr char WIFI_PASSWORD[] = "CHANGE_ME";

WebServer server(80);
uint32_t lastInferenceMs = 0;
uint32_t inferenceSequence = 0;
bool cameraAvailable = false;
bool inferenceAvailable = false;

#if ACCESSABLE_HAS_FOMO
uint8_t* rgbFrame = nullptr;
uint32_t* modelPixels = nullptr;

int getModelSignalData(size_t offset, size_t length, float* output) {
  for (size_t index = 0; index < length; ++index) {
    output[index] = static_cast<float>(modelPixels[offset + index]);
  }
  return 0;
}

bool prepareModelInput(const camera_fb_t* frame) {
  if (frame == nullptr || frame->width > CAMERA_FRAME_WIDTH ||
      frame->height > CAMERA_FRAME_HEIGHT || rgbFrame == nullptr ||
      modelPixels == nullptr) {
    return false;
  }
  if (!fmt2rgb888(frame->buf, frame->len, frame->format, rgbFrame)) return false;

  const uint32_t cropSize = min(frame->width, frame->height);
  const uint32_t cropX = (frame->width - cropSize) / 2;
  const uint32_t cropY = (frame->height - cropSize) / 2;
  for (uint32_t y = 0; y < EI_CLASSIFIER_INPUT_HEIGHT; ++y) {
    const uint32_t sourceY = cropY + (y * cropSize) / EI_CLASSIFIER_INPUT_HEIGHT;
    for (uint32_t x = 0; x < EI_CLASSIFIER_INPUT_WIDTH; ++x) {
      const uint32_t sourceX = cropX + (x * cropSize) / EI_CLASSIFIER_INPUT_WIDTH;
      const size_t sourceIndex = (sourceY * frame->width + sourceX) * 3;
      const uint32_t red = rgbFrame[sourceIndex];
      const uint32_t green = rgbFrame[sourceIndex + 1];
      const uint32_t blue = rgbFrame[sourceIndex + 2];
      modelPixels[y * EI_CLASSIFIER_INPUT_WIDTH + x] =
          (red << 16) | (green << 8) | blue;
    }
  }
  return true;
}

void runFomo(camera_fb_t* frame, JsonArray detections, bool& available) {
  if (!inferenceAvailable || !prepareModelInput(frame)) return;

  signal_t signal;
  signal.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT;
  signal.get_data = getModelSignalData;
  ei_impulse_result_t result = {};
  const EI_IMPULSE_ERROR error = run_classifier(&signal, &result, false);
  if (error != EI_IMPULSE_OK) {
    Serial.printf("FOMO inference failed: %d\n", error);
    return;
  }

  available = true;
  for (uint32_t index = 0; index < result.bounding_boxes_count; ++index) {
    const ei_impulse_result_bounding_box_t& box = result.bounding_boxes[index];
    if (box.value < CONFIDENCE_THRESHOLD || box.width == 0 || box.height == 0) continue;
    if (detections.size() >= MAX_UART_DETECTIONS) break;

    JsonObject detection = detections.add<JsonObject>();
    detection["label"] = box.label;
    detection["confidence"] = box.value;
    detection["x"] = (box.x + box.width / 2.0f) / EI_CLASSIFIER_INPUT_WIDTH;
    detection["y"] = (box.y + box.height / 2.0f) / EI_CLASSIFIER_INPUT_HEIGHT;
  }
}
#endif

bool initializeCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = 5;
  config.pin_d1 = 18;
  config.pin_d2 = 19;
  config.pin_d3 = 21;
  config.pin_d4 = 36;
  config.pin_d5 = 39;
  config.pin_d6 = 34;
  config.pin_d7 = 35;
  config.pin_xclk = 0;
  config.pin_pclk = 22;
  config.pin_vsync = 25;
  config.pin_href = 23;
  config.pin_sccb_sda = 26;
  config.pin_sccb_scl = 27;
  config.pin_pwdn = 32;
  config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_QVGA;
  config.jpeg_quality = 12;
  config.fb_count = psramFound() ? 2 : 1;
  config.grab_mode = CAMERA_GRAB_LATEST;
  config.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  return esp_camera_init(&config) == ESP_OK;
}

void handleStatus() {
  StaticJsonDocument<128> status;
  status["camera"] = cameraAvailable;
  status["psram"] = psramFound();
  status["inference"] = inferenceAvailable ? "FOMO" : "UNAVAILABLE";
  char payload[160];
  serializeJson(status, payload, sizeof(payload));
  server.send(200, "application/json", String(payload));
}

void handleCapture() {
  if (!cameraAvailable) {
    server.send(503, "application/json", "{\"error\":\"camera unavailable\"}");
    return;
  }
  camera_fb_t* frame = esp_camera_fb_get();
  if (frame == nullptr) {
    server.send(503, "application/json", "{\"error\":\"capture failed\"}");
    return;
  }
  WiFiClient client = server.client();
  client.printf("HTTP/1.1 200 OK\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n"
                "Cache-Control: no-store\r\nConnection: close\r\n\r\n",
                static_cast<unsigned>(frame->len));
  client.write(frame->buf, frame->len);
  esp_camera_fb_return(frame);
}

void sendInferencePacket() {
  StaticJsonDocument<768> packet;
  packet["seq"] = inferenceSequence++;
  packet["camera"] = false;
  packet["available"] = false;
  packet["detections"].to<JsonArray>();

  if (cameraAvailable) {
    camera_fb_t* frame = esp_camera_fb_get();
    if (frame != nullptr) {
      packet["camera"] = true;
#if ACCESSABLE_HAS_FOMO
      JsonArray detections = packet["detections"].as<JsonArray>();
      bool available = false;
      runFomo(frame, detections, available);
      packet["available"] = available;
#endif
      esp_camera_fb_return(frame);
    }
  }

  serializeJson(packet, Serial1);
  Serial1.println();
}
}  // namespace

void setup() {
  Serial.begin(115200);
  Serial1.begin(UART_BAUD, SERIAL_8N1, CAM_UART_RX, CAM_UART_TX);

  cameraAvailable = initializeCamera();
  if (!cameraAvailable) Serial.println("Camera initialization failed");
  if (!psramFound()) Serial.println("PSRAM unavailable; FOMO inference must remain disabled");
#if ACCESSABLE_HAS_FOMO
  if (cameraAvailable && psramFound()) {
    rgbFrame = static_cast<uint8_t*>(
        ps_malloc(CAMERA_FRAME_WIDTH * CAMERA_FRAME_HEIGHT * 3));
    modelPixels = static_cast<uint32_t*>(
        ps_malloc(EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT *
                  sizeof(uint32_t)));
    inferenceAvailable = rgbFrame != nullptr && modelPixels != nullptr;
  }
  if (!inferenceAvailable) Serial.println("FOMO unavailable: PSRAM or model buffers missing");
#else
  Serial.println("FOMO unavailable: add the exported Edge Impulse library as model_inferencing.h");
#endif

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  const uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) {
    delay(250);
  }

  server.on("/status", HTTP_GET, handleStatus);
  server.on("/capture", HTTP_GET, handleCapture);
  server.begin();

  Serial.print("ESP32-CAM HTTP address: http://");
  Serial.println(WiFi.localIP());
  Serial.println(inferenceAvailable ? "FOMO inference ready" : "Camera preview mode only");
}

void loop() {
  server.handleClient();
  const uint32_t now = millis();
  if (now - lastInferenceMs >= INFERENCE_INTERVAL_MS) {
    lastInferenceMs = now;
    sendInferencePacket();
  }
}
