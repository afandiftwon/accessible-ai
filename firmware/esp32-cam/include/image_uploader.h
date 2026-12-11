
#pragma once

#include "upload_packet.h"

namespace ImageUploader {
    bool begin();
    bool upload(const UploadPacket& packet);
}
