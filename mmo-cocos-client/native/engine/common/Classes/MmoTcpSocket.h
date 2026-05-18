#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

/** Cross-platform TCP client for mmo_server (length-prefixed protobuf frames). */
class MmoTcpSocket {
public:
    MmoTcpSocket();
    ~MmoTcpSocket();

    bool Connect(const std::string& host, uint16_t port);
    void Close();
    bool IsConnected() const;

    bool Send(const uint8_t* data, size_t len);
    std::vector<std::vector<uint8_t>> PollPackets();

private:
    void RecvLoop();
    bool SendAll(const uint8_t* data, size_t len);

    std::atomic<bool> connected_{false};
    std::atomic<bool> stop_{false};
#ifdef _WIN32
    uintptr_t fd_{static_cast<uintptr_t>(-1)};
#else
    int fd_{-1};
#endif
    std::thread recv_thread_;
    std::mutex mutex_;
    std::vector<uint8_t> recv_buf_;
    std::vector<std::vector<uint8_t>> inbox_;
};
