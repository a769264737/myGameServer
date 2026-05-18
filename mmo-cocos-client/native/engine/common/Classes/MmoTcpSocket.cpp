#include "MmoTcpSocket.h"

#ifdef _WIN32
#include <WinSock2.h>
#include <Ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <cstdio>
#include <cstring>

namespace {
#ifdef _WIN32
using socket_t = SOCKET;
constexpr socket_t kInvalid = INVALID_SOCKET;
void CloseFd(socket_t fd) {
    if (fd != INVALID_SOCKET) {
        closesocket(fd);
    }
}
#else
using socket_t = int;
constexpr socket_t kInvalid = -1;
void CloseFd(socket_t fd) {
    if (fd >= 0) {
        close(fd);
    }
}
#endif

bool ReadPacketLength(const std::vector<uint8_t>& buf, uint32_t* out_len) {
    if (buf.size() < 4) {
        return false;
    }
    uint32_t net = 0;
    memcpy(&net, buf.data(), 4);
    const uint32_t body = ntohl(net);
    if (body > 8 * 1024 * 1024) {
        return false;
    }
    *out_len = body;
    return true;
}
}  // namespace

MmoTcpSocket::MmoTcpSocket() {
#ifdef _WIN32
    WSADATA wsa{};
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
}

MmoTcpSocket::~MmoTcpSocket() {
    Close();
#ifdef _WIN32
    WSACleanup();
#endif
}

bool MmoTcpSocket::Connect(const std::string& host, uint16_t port) {
    Close();

    socket_t fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd == kInvalid) {
        return false;
    }

    sockaddr_in addr{};
    bool have_addr = false;
    if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) == 1) {
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        have_addr = true;
    } else {
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;
        char port_buf[16];
        snprintf(port_buf, sizeof(port_buf), "%u", static_cast<unsigned>(port));
        addrinfo* res = nullptr;
        if (getaddrinfo(host.c_str(), port_buf, &hints, &res) == 0 && res != nullptr) {
            for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
                if (p->ai_family == AF_INET && p->ai_addrlen >= sizeof(sockaddr_in)) {
                    memcpy(&addr, p->ai_addr, sizeof(sockaddr_in));
                    have_addr = true;
                    break;
                }
            }
            freeaddrinfo(res);
        }
    }
    if (!have_addr) {
        CloseFd(fd);
        return false;
    }

    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        CloseFd(fd);
        return false;
    }

#ifdef _WIN32
    fd_ = static_cast<uintptr_t>(fd);
#else
    fd_ = fd;
#endif
    connected_ = true;
    stop_ = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        recv_buf_.clear();
        inbox_.clear();
    }
    recv_thread_ = std::thread(&MmoTcpSocket::RecvLoop, this);
    return true;
}

void MmoTcpSocket::Close() {
    stop_ = true;
    connected_ = false;

#ifdef _WIN32
    socket_t fd = static_cast<socket_t>(fd_);
#else
    socket_t fd = fd_;
#endif
    if (fd != kInvalid) {
#ifdef _WIN32
        shutdown(fd, SD_BOTH);
#else
        shutdown(fd, SHUT_RDWR);
#endif
        CloseFd(fd);
    }
#ifdef _WIN32
    fd_ = static_cast<uintptr_t>(kInvalid);
#else
    fd_ = kInvalid;
#endif

    if (recv_thread_.joinable()) {
        recv_thread_.join();
    }

    std::lock_guard<std::mutex> lock(mutex_);
    recv_buf_.clear();
    inbox_.clear();
}

bool MmoTcpSocket::IsConnected() const {
    return connected_.load();
}

bool MmoTcpSocket::SendAll(const uint8_t* data, size_t len) {
#ifdef _WIN32
    socket_t fd = static_cast<socket_t>(fd_);
#else
    socket_t fd = fd_;
#endif
    if (fd == kInvalid) {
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

bool MmoTcpSocket::Send(const uint8_t* data, size_t len) {
    if (!connected_.load() || data == nullptr || len == 0) {
        return false;
    }
    return SendAll(data, len);
}

void MmoTcpSocket::RecvLoop() {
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
            uint32_t body_len = 0;
            if (!ReadPacketLength(recv_buf_, &body_len)) {
                break;
            }
            if (recv_buf_.size() < 4 + body_len) {
                break;
            }
            std::vector<uint8_t> packet(recv_buf_.begin() + 4, recv_buf_.begin() + 4 + body_len);
            recv_buf_.erase(recv_buf_.begin(), recv_buf_.begin() + 4 + body_len);
            inbox_.push_back(std::move(packet));
        }
    }
}

std::vector<std::vector<uint8_t>> MmoTcpSocket::PollPackets() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::vector<uint8_t>> out;
    out.swap(inbox_);
    return out;
}
