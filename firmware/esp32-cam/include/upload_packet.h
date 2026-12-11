#pragma once

#include <Arduino.h>

struct UploadPacket {
    const uint8_t* data;
    size_t size;

    uint32_t sequence;

    uint16_t width;
    uint16_t height;
};
