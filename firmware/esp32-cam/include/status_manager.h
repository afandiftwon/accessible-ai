
#pragma once

namespace StatusManager {
    void begin();
    void info(const char* message);
    void warning(const char* message);
    void error(const char* message);
}
