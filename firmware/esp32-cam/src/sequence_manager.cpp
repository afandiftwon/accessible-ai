
#include "sequence_manager.h"

namespace SequenceManager {

    namespace {
        uint32_t sequenceId = 0;
    }

    void begin() {
        sequenceId = 0;
    }

    uint32_t next() {
        return ++sequenceId;
    }

    uint32_t current() {
        return sequenceId;
    }

    void reset() {
        sequenceId = 0;
    }

}
