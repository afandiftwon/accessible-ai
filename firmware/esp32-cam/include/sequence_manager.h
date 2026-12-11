
#pragma once

#include <Arduino.h>

namespace SequenceManager {
    void begin();
    uint32_t next();
    uint32_t current();
    void reset();
}
