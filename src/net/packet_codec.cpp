#include "net/packet_codec.h"

#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#endif

bool PacketCodec::Encode(const mmo::net::Envelope& envelope, std::vector<uint8_t>* out) {
    if (out == NULL) {
        return false;
    }

    std::string payload;
    if (!envelope.SerializeToString(&payload)) {
        return false;
    }

    const uint32_t body_size = static_cast<uint32_t>(payload.size());
    const uint32_t body_size_net = htonl(body_size);
    out->resize(4 + body_size);
    memcpy(&(*out)[0], &body_size_net, 4);
    if (body_size > 0) {
        memcpy(&(*out)[4], payload.data(), body_size);
    }
    return true;
}

bool PacketCodec::TryDecode(std::vector<uint8_t>* in_buffer, mmo::net::Envelope* out) {
    if (in_buffer == NULL || out == NULL) {
        return false;
    }
    if (in_buffer->size() < 4) {
        return false;
    }

    uint32_t body_size_net = 0;
    memcpy(&body_size_net, &(*in_buffer)[0], 4);
    const uint32_t body_size = ntohl(body_size_net);
    if (body_size > 8 * 1024 * 1024) {
        return false;
    }
    if (in_buffer->size() < 4 + body_size) {
        return false;
    }

    const bool ok = out->ParseFromArray(&(*in_buffer)[4], static_cast<int>(body_size));
    in_buffer->erase(in_buffer->begin(), in_buffer->begin() + 4 + body_size);
    return ok;
}
