#include "net/tcp_session.h"

#include "net/packet_codec.h"

#ifdef _WIN32
#include <WinSock2.h>
#include <Ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <chrono>
#include <cstring>

namespace mmo::net {
namespace {

#ifdef _WIN32
using socket_t = SOCKET;
constexpr socket_t kInvalidSocket = INVALID_SOCKET;
void CloseSocket(socket_t fd) {
    if (fd != INVALID_SOCKET) {
        closesocket(fd);
    }
}
#else
using socket_t = int;
constexpr socket_t kInvalidSocket = -1;
void CloseSocket(socket_t fd) {
    if (fd >= 0) {
        close(fd);
    }
}
#endif

}  // namespace

TcpSession::TcpSession() {
#ifdef _WIN32
    WSADATA wsa_data;
    WSAStartup(MAKEWORD(2, 2), &wsa_data);
#endif
}

TcpSession::~TcpSession() {
    Disconnect();
#ifdef _WIN32
    WSACleanup();
#endif
}

bool TcpSession::Connect(const std::string& host, uint16_t port) {
    Disconnect();

    socket_t fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd == kInvalidSocket) {
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        CloseSocket(fd);
        return false;
    }

    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        CloseSocket(fd);
        return false;
    }

#ifdef _WIN32
    fd_ = static_cast<uintptr_t>(fd);
#else
    fd_ = fd;
#endif
    connected_ = true;
    stop_ = false;
    recv_thread_ = std::thread(&TcpSession::RecvLoop, this);
    return true;
}

void TcpSession::Disconnect() {
    stop_ = true;
    connected_ = false;

#ifdef _WIN32
    socket_t fd = static_cast<socket_t>(fd_);
#else
    socket_t fd = fd_;
#endif
    if (fd != kInvalidSocket) {
        shutdown(fd, 2);
        CloseSocket(fd);
    }
#ifdef _WIN32
    fd_ = static_cast<uintptr_t>(kInvalidSocket);
#else
    fd_ = kInvalidSocket;
#endif

    if (recv_thread_.joinable()) {
        recv_thread_.join();
    }

    std::lock_guard<std::mutex> lock(mutex_);
    recv_buf_.clear();
    inbox_.clear();
}

bool TcpSession::IsConnected() const {
    return connected_.load();
}

bool TcpSession::SendAll(const uint8_t* data, size_t len) {
#ifdef _WIN32
    socket_t fd = static_cast<socket_t>(fd_);
#else
    socket_t fd = fd_;
#endif
    if (fd == kInvalidSocket) {
        return false;
    }
    size_t total = 0;
    while (total < len) {
        const int n = send(fd, reinterpret_cast<const char*>(data + total),
                           static_cast<int>(len - total), 0);
        if (n <= 0) {
            return false;
        }
        total += static_cast<size_t>(n);
    }
    return true;
}

bool TcpSession::SendEnvelope(uint32_t msg_id, const std::string& payload) {
    if (!connected_.load()) {
        return false;
    }
    mmo::net::Envelope env;
    env.set_msg_id(msg_id);
    env.set_timestamp_ms(static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count()));
    env.set_payload(payload);
    std::vector<uint8_t> bytes;
    if (!PacketCodec::Encode(env, &bytes)) {
        return false;
    }
    return SendAll(bytes.data(), bytes.size());
}

void TcpSession::RecvLoop() {
#ifdef _WIN32
    socket_t fd = static_cast<socket_t>(fd_);
#else
    socket_t fd = fd_;
#endif
    std::vector<uint8_t> chunk(8192);
    while (!stop_.load()) {
        const int n = recv(fd, reinterpret_cast<char*>(chunk.data()),
                           static_cast<int>(chunk.size()), 0);
        if (n <= 0) {
            connected_ = false;
            break;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        recv_buf_.insert(recv_buf_.end(), chunk.begin(), chunk.begin() + n);
        while (true) {
            mmo::net::Envelope env;
            if (!PacketCodec::TryDecode(&recv_buf_, &env)) {
                break;
            }
            inbox_.push_back(env);
        }
    }
}

void TcpSession::Poll() {}

bool TcpSession::PopEnvelope(mmo::net::Envelope* out) {
    if (out == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (inbox_.empty()) {
        return false;
    }
    *out = inbox_.front();
    inbox_.erase(inbox_.begin());
    return true;
}

}  // namespace mmo::net
