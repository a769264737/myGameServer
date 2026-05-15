#pragma once

#include <stdint.h>
#include <functional>
#include <string>
#include <vector>

#ifdef _WIN32
typedef uintptr_t socket_t;
#else
typedef int socket_t;
#endif

class IProactor {
public:
    typedef std::function<void(socket_t)> AcceptHandler;
    typedef std::function<void(socket_t, const std::vector<uint8_t>&)> ReadHandler;
    typedef std::function<void(socket_t)> CloseHandler;

    virtual ~IProactor() {}

    virtual bool Start(const std::string& bind_ip, uint16_t bind_port,
                       const AcceptHandler& on_accept,
                       const ReadHandler& on_read,
                       const CloseHandler& on_close) = 0;
    virtual bool AsyncWrite(socket_t fd, const std::vector<uint8_t>& bytes) = 0;
    virtual void Stop() = 0;
};
