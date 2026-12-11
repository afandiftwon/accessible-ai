#pragma once

#include "esp_camera.h"

namespace CameraManager {
    bool begin();
    camera_fb_t* capture();
    void release(camera_fb_t* frame);
    bool isReady();
}
