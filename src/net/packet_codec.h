#pragma once

#include <stdint.h>
#include <vector>

#include "messages.pb.h"

class PacketCodec {
public:
    static bool Encode(const mmo::net::Envelope& envelope, std::vector<uint8_t>* out);
    static bool TryDecode(std::vector<uint8_t>* in_buffer, mmo::net::Envelope* out);
};
