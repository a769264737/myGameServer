#include "net/proactor/linux_proactor.h"

#ifndef _WIN32

#include "common/logger.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sstream>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

LinuxProactor::LinuxProactor()
    : listen_fd_(-1), epoll_fd_(-1), use_io_uring_(false), running_(false) {}

LinuxProactor::~LinuxProactor() {
    Stop();
}

bool LinuxProactor::Start(const std::string& bind_ip, uint16_t bind_port,
                          const AcceptHandler& on_accept,
                          const ReadHandler& on_read,
                          const CloseHandler& on_close) {
    on_accept_ = on_accept;
    on_read_ = on_read;
    on_close_ = on_close;

    if (!InitListen(bind_ip, bind_port)) {
        return false;
    }

    use_io_uring_ = TryInitIoUring();
    if (use_io_uring_) {
        Logger::Instance().Info("linux backend: io_uring preferred, epoll fallback loop enabled in v1");
    } else {
        Logger::Instance().Info("linux backend: io_uring unavailable, using epoll fallback");
    }

    epoll_fd_ = epoll_create1(0);
    if (epoll_fd_ < 0) {
        Logger::Instance().Error("epoll_create1 failed");
        return false;
    }

    epoll_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.events = EPOLLIN;
    ev.data.fd = listen_fd_;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, listen_fd_, &ev) != 0) {
        Logger::Instance().Error("epoll_ctl add listen_fd failed");
        return false;
    }

    running_ = true;
    loop_thread_ = std::thread(&LinuxProactor::RunLoop, this);
    return true;
}

bool LinuxProactor::AsyncWrite(socket_t fd, const std::vector<uint8_t>& bytes) {
    if (!running_) {
        return false;
    }
    if (bytes.empty()) {
        return true;
    }

    ssize_t sent = send(fd, &bytes[0], bytes.size(), 0);
    if (sent < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            std::lock_guard<std::mutex> lock(write_mutex_);
            pending_write_[fd].insert(pending_write_[fd].end(), bytes.begin(), bytes.end());
            return true;
        }
        CloseSocket(fd);
        return false;
    }
    if (static_cast<size_t>(sent) < bytes.size()) {
        std::lock_guard<std::mutex> lock(write_mutex_);
        pending_write_[fd].insert(pending_write_[fd].end(), bytes.begin() + sent, bytes.end());
    }
    return true;
}

void LinuxProactor::Stop() {
    const bool was_running = running_.exchange(false);
    if (!was_running) {
        return;
    }

    if (loop_thread_.joinable()) {
        loop_thread_.join();
    }

    if (listen_fd_ >= 0) {
        close(listen_fd_);
        listen_fd_ = -1;
    }
    if (epoll_fd_ >= 0) {
        close(epoll_fd_);
        epoll_fd_ = -1;
    }
}

bool LinuxProactor::InitListen(const std::string& bind_ip, uint16_t bind_port) {
    listen_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) {
        Logger::Instance().Error("socket create failed");
        return false;
    }

    int reuse = 1;
    setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    int flags = fcntl(listen_fd_, F_GETFL, 0);
    fcntl(listen_fd_, F_SETFL, flags | O_NONBLOCK);

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(bind_port);
    addr.sin_addr.s_addr = bind_ip.empty() ? INADDR_ANY : inet_addr(bind_ip.c_str());

    if (bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        Logger::Instance().Error("bind failed");
        return false;
    }
    if (listen(listen_fd_, 1024) != 0) {
        Logger::Instance().Error("listen failed");
        return false;
    }
    return true;
}

bool LinuxProactor::TryInitIoUring() {
    return false;
}

void LinuxProactor::RunLoop() {
    RunEpollLoop();
}

void LinuxProactor::RunEpollLoop() {
    epoll_event events[128];
    std::vector<uint8_t> buffer(8192);
    const size_t kMaxReadBytesPerEvent = 1024 * 1024; // 1MB per fd per epoll round

    while (running_) {
        const int n = epoll_wait(epoll_fd_, events, 128, 500);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            Logger::Instance().Error("epoll_wait failed");
            break;
        }
        for (int i = 0; i < n; ++i) {
            const int fd = events[i].data.fd;
            if (fd == listen_fd_) {
                while (true) {
                    int client = accept(listen_fd_, NULL, NULL);
                    if (client < 0) {
                        break;
                    }
                    int flags = fcntl(client, F_GETFL, 0);
                    fcntl(client, F_SETFL, flags | O_NONBLOCK);
                    epoll_event ev;
                    memset(&ev, 0, sizeof(ev));
                    ev.events = EPOLLIN | EPOLLOUT | EPOLLRDHUP;
                    ev.data.fd = client;
                    epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, client, &ev);
                    if (on_accept_) {
                        on_accept_(client);
                    }
                }
                continue;
            }

            if ((events[i].events & EPOLLRDHUP) != 0) {
                CloseSocket(fd);
                continue;
            }
            if ((events[i].events & EPOLLIN) != 0) {
                size_t bytes_read_this_event = 0;
                while (true) {
                    ssize_t read_size = recv(fd, &buffer[0], buffer.size(), 0);
                    if (read_size == 0) {
                        CloseSocket(fd);
                        break;
                    }
                    if (read_size < 0) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break;
                        }
                        CloseSocket(fd);
                        break;
                    }
                    if (on_read_) {
                        std::vector<uint8_t> chunk(buffer.begin(), buffer.begin() + read_size);
                        on_read_(fd, chunk);
                    }

                    bytes_read_this_event += static_cast<size_t>(read_size);
                    if (bytes_read_this_event >= kMaxReadBytesPerEvent) {
                        std::ostringstream os;
                        os << "read throttled fd=" << fd
                           << " bytes_in_round=" << bytes_read_this_event;
                        Logger::Instance().Info(os.str());
                        break;
                    }
                }
            }

            if ((events[i].events & EPOLLOUT) != 0) {
                std::lock_guard<std::mutex> lock(write_mutex_);
                std::map<socket_t, std::vector<uint8_t> >::iterator it = pending_write_.find(fd);
                if (it != pending_write_.end() && !it->second.empty()) {
                    ssize_t sent = send(fd, &it->second[0], it->second.size(), 0);
                    if (sent > 0) {
                        it->second.erase(it->second.begin(), it->second.begin() + sent);
                    }
                    if (it->second.empty()) {
                        pending_write_.erase(it);
                    }
                }
            }
        }
    }
}

void LinuxProactor::CloseSocket(socket_t fd) {
    epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, NULL);
    close(fd);
    if (on_close_) {
        on_close_(fd);
    }
}

#endif
