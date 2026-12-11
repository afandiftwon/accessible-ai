#pragma once

namespace CaptureScheduler {
    void begin();
    bool shouldCapture();
    void markCaptured();
}