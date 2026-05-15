#pragma once

#ifndef _WIN32

#include <atomic>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "net/proactor/proactor.h"

class LinuxProactor : public IProactor {
public:
    LinuxProactor();
    ~LinuxProactor();

    bool Start(const std::string& bind_ip, uint16_t bind_port,
               const AcceptHandler& on_accept,
               const ReadHandler& on_read,
               const CloseHandler& on_close);
    bool AsyncWrite(socket_t fd, const std::vector<uint8_t>& bytes);
    void Stop();

private:
    bool InitListen(const std::string& bind_ip, uint16_t bind_port);
    bool TryInitIoUring();
    void RunLoop();
    void RunEpollLoop();
    void CloseSocket(socket_t fd);

    int listen_fd_;
    int epoll_fd_;
    bool use_io_uring_;
    std::atomic<bool> running_;
    std::thread loop_thread_;

    AcceptHandler on_accept_;
    ReadHandler on_read_;
    CloseHandler on_close_;

    std::mutex write_mutex_;
    std::map<socket_t, std::vector<uint8_t> > pending_write_;
};

#endif
