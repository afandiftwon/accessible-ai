
#include <Arduino.h>

#include "config.h"
#include "upload_packet.h"

#include "status_manager.h"
#include "camera_manager.h"
#include "wifi_manager.h"
#include "image_uploader.h"
#include "capture_scheduler.h"
#include "sequence_manager.h"
#include "retry_manager.h"

// =====================================================
// SETUP
// =====================================================

void setup() {
    StatusManager::begin();

    StatusManager::info("Starting AccessAble AI ESP32-CAM...");

    // Initialize sequence manager
    SequenceManager::begin();

    // Initialize retry manager
    RetryManager::begin();

    // Initialize camera
    if (!CameraManager::begin()) {
        StatusManager::error("Camera initialization failed.");
        return;
    }

    // Initialize WiFi
    if (!WiFiManager::begin()) {
        StatusManager::warning("Initial WiFi connection failed.");
    }

    // Initialize uploader
    // Initialize uploader
    if (!ImageUploader::begin()) {
        StatusManager::error("HTTP uploader initialization failed.");
        return;
    }

    // Initialize capture scheduler
    CaptureScheduler::begin();

    StatusManager::info("ESP32-CAM initialization completed.");
}

// =====================================================
// LOOP
// =====================================================

void loop() {
    // Maintain WiFi connection
    WiFiManager::maintain();

    // Stop capture if camera is unavailable
    if (!CameraManager::isReady()) {
        delay(100);
        return;
    }

    // Check capture schedule
    if (!CaptureScheduler::shouldCapture()) {
        delay(10);
        return;
    }

    // Mark this capture cycle
    CaptureScheduler::markCaptured();

    // Check WiFi connection
    if (!WiFiManager::isConnected()) {
        StatusManager::warning("WiFi unavailable. Skipping frame.");
        return;
    }

    // Capture frame
    camera_fb_t* frame = CameraManager::capture();

    if (frame == nullptr) {
        StatusManager::warning("Frame capture failed.");
        return;
    }

    // Build upload packet
    UploadPacket packet {
        .data = frame->buf,
        .size = frame->len,
        .sequence = SequenceManager::next(),
        .width = frame->width,
        .height = frame->height
    };

    // Upload frame
    bool uploaded = ImageUploader::upload(packet);

    for (uint8_t attempt = 0;
        !uploaded && RetryManager::canRetry(attempt);
        attempt++) {

        if (!WiFiManager::isConnected()) {
            StatusManager::warning("WiFi disconnected. Retry aborted.");
            break;
        }

        RetryManager::wait(attempt);

        if (!WiFiManager::isConnected()) {
            StatusManager::warning("WiFi disconnected. Retry aborted.");
            break;
        }

        Serial.printf("[RETRY] Attempt %u/%u\n",
            static_cast<unsigned>(attempt + 1),
            static_cast<unsigned>(HTTP_MAX_RETRIES));

        uploaded = ImageUploader::upload(packet);
    }

    if (!uploaded) {
        StatusManager::warning("Frame upload failed after retries.");
    }

    // Release camera framebuffer
    CameraManager::release(frame);
}
