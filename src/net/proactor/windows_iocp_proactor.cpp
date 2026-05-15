#include "net/proactor/windows_iocp_proactor.h"

#ifdef _WIN32

#include "common/logger.h"

#include <MSWSock.h>
#include <Ws2tcpip.h>

WindowsIocpProactor::WindowsIocpProactor()
    : listen_fd_(INVALID_SOCKET), iocp_(NULL), running_(false) {}

WindowsIocpProactor::~WindowsIocpProactor() {
    Stop();
}

bool WindowsIocpProactor::Start(const std::string& bind_ip, uint16_t bind_port,
                                const AcceptHandler& on_accept,
                                const ReadHandler& on_read,
                                const CloseHandler& on_close) {
    on_accept_ = on_accept;
    on_read_ = on_read;
    on_close_ = on_close;

    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        Logger::Instance().Error("WSAStartup failed");
        return false;
    }
    if (!InitListen(bind_ip, bind_port)) {
        return false;
    }

    iocp_ = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
    if (iocp_ == NULL) {
        Logger::Instance().Error("CreateIoCompletionPort failed");
        return false;
    }

    running_ = true;
    accept_thread_ = std::thread(&WindowsIocpProactor::AcceptLoop, this);

    const int worker_count = 2;
    for (int i = 0; i < worker_count; ++i) {
        workers_.push_back(std::thread(&WindowsIocpProactor::WorkerLoop, this));
    }
    return true;
}

bool WindowsIocpProactor::AsyncWrite(socket_t fd, const std::vector<uint8_t>& bytes) {
    if (!running_ || bytes.empty()) {
        return false;
    }
    IoContext* ctx = new IoContext();
    ZeroMemory(&ctx->overlapped, sizeof(ctx->overlapped));
    ctx->type = IO_SEND;
    ctx->fd = static_cast<SOCKET>(fd);
    ctx->payload = bytes;
    ctx->wsabuf.buf = reinterpret_cast<char*>(&ctx->payload[0]);
    ctx->wsabuf.len = static_cast<ULONG>(ctx->payload.size());

    DWORD sent_bytes = 0;
    const int rc = WSASend(ctx->fd, &ctx->wsabuf, 1, &sent_bytes, 0, &ctx->overlapped, NULL);
    if (rc != 0 && WSAGetLastError() != WSA_IO_PENDING) {
        delete ctx;
        CloseSocket(static_cast<SOCKET>(fd));
        return false;
    }
    return true;
}

void WindowsIocpProactor::Stop() {
    const bool was_running = running_.exchange(false);
    if (!was_running) {
        return;
    }

    if (accept_thread_.joinable()) {
        accept_thread_.join();
    }

    for (size_t i = 0; i < workers_.size(); ++i) {
        PostQueuedCompletionStatus(iocp_, 0, 0, NULL);
    }
    for (size_t i = 0; i < workers_.size(); ++i) {
        if (workers_[i].joinable()) {
            workers_[i].join();
        }
    }
    workers_.clear();

    {
        std::lock_guard<std::mutex> lock(sockets_mutex_);
        for (std::map<SOCKET, bool>::iterator it = sockets_.begin(); it != sockets_.end(); ++it) {
            closesocket(it->first);
        }
        sockets_.clear();
    }

    if (listen_fd_ != INVALID_SOCKET) {
        closesocket(listen_fd_);
        listen_fd_ = INVALID_SOCKET;
    }
    if (iocp_ != NULL) {
        CloseHandle(iocp_);
        iocp_ = NULL;
    }
    WSACleanup();
}

bool WindowsIocpProactor::InitListen(const std::string& bind_ip, uint16_t bind_port) {
    listen_fd_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listen_fd_ == INVALID_SOCKET) {
        Logger::Instance().Error("socket create failed");
        return false;
    }

    u_long non_block = 1;
    ioctlsocket(listen_fd_, FIONBIO, &non_block);

    sockaddr_in addr;
    ZeroMemory(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(bind_port);
    if (bind_ip.empty()) {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        inet_pton(AF_INET, bind_ip.c_str(), &addr.sin_addr);
    }

    if (bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        Logger::Instance().Error("bind failed");
        return false;
    }
    if (listen(listen_fd_, SOMAXCONN) != 0) {
        Logger::Instance().Error("listen failed");
        return false;
    }
    return true;
}

void WindowsIocpProactor::AcceptLoop() {
    while (running_) {
        sockaddr_in client_addr;
        int len = sizeof(client_addr);
        SOCKET client = accept(listen_fd_, reinterpret_cast<sockaddr*>(&client_addr), &len);
        if (client == INVALID_SOCKET) {
            Sleep(10);
            continue;
        }

        CreateIoCompletionPort(reinterpret_cast<HANDLE>(client), iocp_, static_cast<ULONG_PTR>(client), 0);
        {
            std::lock_guard<std::mutex> lock(sockets_mutex_);
            sockets_[client] = true;
        }
        if (on_accept_) {
            on_accept_(static_cast<socket_t>(client));
        }
        PostRecv(client);
    }
}

void WindowsIocpProactor::WorkerLoop() {
    while (running_) {
        DWORD transferred = 0;
        ULONG_PTR key = 0;
        OVERLAPPED* overlapped = NULL;
        const BOOL ok = GetQueuedCompletionStatus(iocp_, &transferred, &key, &overlapped, 1000);
        if (!running_) {
            break;
        }
        if (overlapped == NULL) {
            continue;
        }

        IoContext* ctx = reinterpret_cast<IoContext*>(overlapped);
        if (!ok || transferred == 0) {
            SOCKET fd = ctx->fd;
            delete ctx;
            CloseSocket(fd);
            continue;
        }

        if (ctx->type == IO_RECV) {
            std::vector<uint8_t> bytes(ctx->payload.begin(), ctx->payload.begin() + transferred);
            SOCKET fd = ctx->fd;
            if (on_read_) {
                on_read_(static_cast<socket_t>(fd), bytes);
            }
            delete ctx;
            PostRecv(fd);
        } else {
            delete ctx;
        }
    }
}

bool WindowsIocpProactor::PostRecv(SOCKET fd) {
    IoContext* ctx = new IoContext();
    ZeroMemory(&ctx->overlapped, sizeof(ctx->overlapped));
    ctx->type = IO_RECV;
    ctx->fd = fd;
    ctx->payload.resize(8192);
    ctx->wsabuf.buf = reinterpret_cast<char*>(&ctx->payload[0]);
    ctx->wsabuf.len = static_cast<ULONG>(ctx->payload.size());

    DWORD flags = 0;
    DWORD recved = 0;
    const int rc = WSARecv(fd, &ctx->wsabuf, 1, &recved, &flags, &ctx->overlapped, NULL);
    if (rc != 0 && WSAGetLastError() != WSA_IO_PENDING) {
        delete ctx;
        return false;
    }
    return true;
}

void WindowsIocpProactor::CloseSocket(SOCKET fd) {
    {
        std::lock_guard<std::mutex> lock(sockets_mutex_);
        std::map<SOCKET, bool>::iterator it = sockets_.find(fd);
        if (it == sockets_.end()) {
            return;
        }
        sockets_.erase(it);
    }
    closesocket(fd);
    if (on_close_) {
        on_close_(static_cast<socket_t>(fd));
    }
}

#endif
