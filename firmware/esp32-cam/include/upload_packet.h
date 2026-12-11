#pragma once

#include <Arduino.h>

struct UploadPacket {
    uint8_t* data;
    size_t size;

    uint32_t sequence;

    size_t width;
    size_t height;
};
