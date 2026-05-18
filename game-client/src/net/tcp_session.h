#pragma once

#include "messages.pb.h"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace mmo::net {

class TcpSession {
public:
    TcpSession();
    ~TcpSession();

    bool Connect(const std::string& host, uint16_t port);
    void Disconnect();
    bool IsConnected() const;

    bool SendEnvelope(uint32_t msg_id, const std::string& payload);

    void Poll();
    bool PopEnvelope(mmo::net::Envelope* out);

private:
    void RecvLoop();
    bool SendAll(const uint8_t* data, size_t len);

    std::atomic<bool> connected_{false};
    std::atomic<bool> stop_{false};
#ifdef _WIN32
    uintptr_t fd_ = static_cast<uintptr_t>(-1);
#else
    int fd_ = -1;
#endif
    std::thread recv_thread_;
    std::mutex mutex_;
    std::vector<uint8_t> recv_buf_;
    std::vector<mmo::net::Envelope> inbox_;
};

}  // namespace mmo::net
