#pragma once

#ifdef _WIN32

#include <atomic>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include <WinSock2.h>
#include <Windows.h>

#include "net/proactor/proactor.h"

class WindowsIocpProactor : public IProactor {
public:
    WindowsIocpProactor();
    ~WindowsIocpProactor();

    bool Start(const std::string& bind_ip, uint16_t bind_port,
               const AcceptHandler& on_accept,
               const ReadHandler& on_read,
               const CloseHandler& on_close);
    bool AsyncWrite(socket_t fd, const std::vector<uint8_t>& bytes);
    void Stop();

private:
    enum IoType {
        IO_RECV = 1,
        IO_SEND = 2
    };

    struct IoContext {
        OVERLAPPED overlapped;
        WSABUF wsabuf;
        IoType type;
        SOCKET fd;
        std::vector<uint8_t> payload;
    };

    bool InitListen(const std::string& bind_ip, uint16_t bind_port);
    void AcceptLoop();
    void WorkerLoop();
    bool PostRecv(SOCKET fd);
    void CloseSocket(SOCKET fd);

    SOCKET listen_fd_;
    HANDLE iocp_;
    std::atomic<bool> running_;
    std::thread accept_thread_;
    std::vector<std::thread> workers_;
    std::mutex sockets_mutex_;
    std::map<SOCKET, bool> sockets_;

    AcceptHandler on_accept_;
    ReadHandler on_read_;
    CloseHandler on_close_;
};

#endif
