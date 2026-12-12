#include <Arduino.h>
#include "esp_camera.h"
#include "esp_err.h"

#include "camera_manager.h"

// =====================================================
// AI THINKER ESP32-CAM PIN CONFIGURATION
// =====================================================

namespace
{

    constexpr int CAM_PIN_PWDN = 32;
    constexpr int CAM_PIN_RESET = -1;
    constexpr int CAM_PIN_XCLK = 0;

    constexpr int CAM_PIN_SIOD = 26;
    constexpr int CAM_PIN_SIOC = 27;

    constexpr int CAM_PIN_Y9 = 35;
    constexpr int CAM_PIN_Y8 = 34;
    constexpr int CAM_PIN_Y7 = 39;
    constexpr int CAM_PIN_Y6 = 36;
    constexpr int CAM_PIN_Y5 = 21;
    constexpr int CAM_PIN_Y4 = 19;
    constexpr int CAM_PIN_Y3 = 18;
    constexpr int CAM_PIN_Y2 = 5;

    constexpr int CAM_PIN_VSYNC = 25;
    constexpr int CAM_PIN_HREF = 23;
    constexpr int CAM_PIN_PCLK = 22;

    constexpr int CAMERA_XCLK_FREQ = 20000000;
    constexpr int CAMERA_JPEG_QUALITY = 12;

    bool cameraReady = false;

    // =====================================================
    // BUILD CAMERA CONFIGURATION
    // =====================================================

    camera_config_t createCameraConfig()
    {
        camera_config_t config = {};

        config.pin_pwdn = CAM_PIN_PWDN;
        config.pin_reset = CAM_PIN_RESET;
        config.pin_xclk = CAM_PIN_XCLK;

        config.pin_sccb_sda = CAM_PIN_SIOD;
        config.pin_sccb_scl = CAM_PIN_SIOC;

        config.pin_d7 = CAM_PIN_Y9;
        config.pin_d6 = CAM_PIN_Y8;
        config.pin_d5 = CAM_PIN_Y7;
        config.pin_d4 = CAM_PIN_Y6;
        config.pin_d3 = CAM_PIN_Y5;
        config.pin_d2 = CAM_PIN_Y4;
        config.pin_d1 = CAM_PIN_Y3;
        config.pin_d0 = CAM_PIN_Y2;

        config.pin_vsync = CAM_PIN_VSYNC;
        config.pin_href = CAM_PIN_HREF;
        config.pin_pclk = CAM_PIN_PCLK;

        config.xclk_freq_hz = CAMERA_XCLK_FREQ;

        config.ledc_timer = LEDC_TIMER_0;
        config.ledc_channel = LEDC_CHANNEL_0;

        // JPEG output for HTTP image upload
        config.pixel_format = PIXFORMAT_JPEG;
        // VGA: 640 x 480
        config.frame_size = FRAMESIZE_VGA;
        // JPEG quality: lower value means higher quality
        config.jpeg_quality = CAMERA_JPEG_QUALITY;
        // Single framebuffer to reduce RAM usage
        config.fb_count = 2;

        // Select framebuffer location based on available PSRAM
        config.fb_location = CAMERA_FB_IN_PSRAM;

        config.grab_mode = CAMERA_GRAB_LATEST;

        return config;
    }

} // anonymous namespace

// =====================================================
// CAMERA MANAGER
// =====================================================

namespace CameraManager
{

    // Initialize camera
    bool begin()
    {
        Serial.println("[CAMERA] Initializing camera...");

        if (cameraReady)
        {
            Serial.println("[CAMERA] Camera already initialized.");
            return true;
        }

        bool hasPSRAM = psramFound();

        Serial.printf(
            "[CAMERA] PSRAM: %s\n",
            hasPSRAM ? "Available" : "Not available");

        if (!hasPSRAM)
        {
            Serial.println(
                "[CAMERA] WARNING: VGA capture may fail without PSRAM.");
        }

        camera_config_t config = createCameraConfig();

        esp_err_t err = esp_camera_init(&config);

        if (err != ESP_OK)
        {
            Serial.printf(
                "[CAMERA] Initialization failed. Error: 0x%x\n",
                err);

            cameraReady = false;
            return false;
        }

        cameraReady = true;

        // Get camera sensor information
        sensor_t *sensor = esp_camera_sensor_get();

        if (sensor != nullptr)
        {
            Serial.printf(
                "[CAMERA] Sensor PID: 0x%04X\n",
                sensor->id.PID);

            Serial.println("[CAMERA] Sensor detected.");
        }

        Serial.println("[CAMERA] Initialization successful.");
        Serial.println("[CAMERA] Resolution: VGA (640x480)");
        Serial.println("[CAMERA] Format: JPEG");
        Serial.println("[CAMERA] Framebuffer count: 2");

        return true;
    }

    // Capture one frame
    camera_fb_t *capture()
    {
        if (!cameraReady)
        {
            Serial.println("[CAMERA] Capture rejected: camera not ready.");
            return nullptr;
        }

        camera_fb_t *frame = esp_camera_fb_get();

        if (frame == nullptr)
        {
            Serial.println("[CAMERA] Failed to capture frame.");
            return nullptr;
        }

        if (frame->format != PIXFORMAT_JPEG)
        {
            Serial.println("[CAMERA] Invalid frame format.");

            esp_camera_fb_return(frame);
            return nullptr;
        }

        Serial.printf(
            "[CAMERA] Frame captured: %zux%zu, %zu bytes\n",
            frame->width,
            frame->height,
            frame->len);

        return frame;
    }

    // Return framebuffer to camera driver
    void release(camera_fb_t *frame)
    {
        if (frame == nullptr)
        {
            return;
        }

        esp_camera_fb_return(frame);
    }

    // Check camera initialization status
    bool isReady()
    {
        return cameraReady;
    }

} // namespace CameraManager

#define SERVER_URL "https://bug-suggestions-shape-clarke.trycloudflare.com/api/v1/frame"
