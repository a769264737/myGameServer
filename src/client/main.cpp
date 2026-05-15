#include "messages.pb.h"
#include "net/packet_codec.h"

#ifdef _WIN32
#include <WinSock2.h>
#include <Ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <cstdlib>
#include <cstring>
#include <chrono>
#include <limits>
#include <iostream>
#include <thread>
#include <string>
#include <vector>

namespace {
const uint32_t kMsgHeartbeatReq = 1;
const uint32_t kMsgHeartbeatRsp = 2;
const uint32_t kMsgFrameInputReq = 3;
const uint32_t kMsgFrameUpdateNtf = 4;

uint64_t NowMs() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
}

bool SendAll(int fd, const uint8_t* data, size_t len) {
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

bool TryRecvEnvelope(int fd, std::vector<uint8_t>* packet_buf, mmo::net::Envelope* out_env) {
    if (PacketCodec::TryDecode(packet_buf, out_env)) {
        return true;
    }

    std::vector<uint8_t> recv_buf(8192);
    const int n = recv(fd, reinterpret_cast<char*>(&recv_buf[0]), static_cast<int>(recv_buf.size()), 0);
    if (n <= 0) {
        return false;
    }
    packet_buf->insert(packet_buf->end(), recv_buf.begin(), recv_buf.begin() + n);
    return PacketCodec::TryDecode(packet_buf, out_env);
}
}

int main(int argc, char** argv) {
    std::string ip = "127.0.0.1";
    uint16_t port = 5000;
    if (argc > 1) {
        ip = argv[1];
    }
    if (argc > 2) {
        port = static_cast<uint16_t>(std::atoi(argv[2]));
    }

#ifdef _WIN32
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        std::cerr << "WSAStartup failed" << std::endl;
        return 1;
    }
#endif

    const int fd = static_cast<int>(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (fd < 0) {
        std::cerr << "socket create failed" << std::endl;
        return 2;
    }

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);

    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        std::cerr << "connect failed: " << ip << ":" << port << std::endl;
#ifdef _WIN32
        closesocket(fd);
        WSACleanup();
#else
        close(fd);
#endif
        return 3;
    }

    const int recv_timeout_ms = 1500;
#ifdef _WIN32
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&recv_timeout_ms), sizeof(recv_timeout_ms));
#else
    timeval tv;
    tv.tv_sec = recv_timeout_ms / 1000;
    tv.tv_usec = (recv_timeout_ms % 1000) * 1000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif

    uint32_t next_input_frame = 1;
    uint64_t sent = 0;
    uint64_t recv_ok = 0;
    uint64_t recv_timeout = 0;
    std::vector<uint8_t> packet_buf;
    std::cout << "frame sync loop started, target=" << ip << ":" << port << std::endl;
    while (true) {
        const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();

        mmo::net::FrameInputReq req;
        req.set_frame_id(next_input_frame);
        req.set_input_bits(next_input_frame % 2 == 0 ? 1 : 2);
        std::string req_payload;
        req.SerializeToString(&req_payload);

        mmo::net::Envelope env;
        env.set_msg_id(kMsgFrameInputReq);
        env.set_timestamp_ms(NowMs());
        env.set_payload(req_payload);

        std::vector<uint8_t> bytes;
        if (!PacketCodec::Encode(env, &bytes)) {
            std::cerr << "encode heartbeat failed" << std::endl;
            break;
        }
        if (!SendAll(fd, &bytes[0], bytes.size())) {
            std::cerr << "send failed" << std::endl;
            break;
        }
        ++sent;
        ++next_input_frame;

        mmo::net::Envelope frame_env;
        if (!TryRecvEnvelope(fd, &packet_buf, &frame_env)) {
            ++recv_timeout;
            std::cout << "[send=" << sent << "] recv timeout total_timeout=" << recv_timeout << std::endl;
        } else if (frame_env.msg_id() == kMsgFrameUpdateNtf) {
            mmo::net::FrameUpdateNtf ntf;
            if (!ntf.ParseFromString(frame_env.payload())) {
                std::cout << "[send=" << sent << "] parse frame update failed" << std::endl;
            } else {
                ++recv_ok;
                std::cout << "frame=" << ntf.frame_id() << " inputs=" << ntf.inputs_size()
                          << " recv_ok=" << recv_ok << " timeout=" << recv_timeout << std::endl;
            }
        } else if (frame_env.msg_id() == kMsgHeartbeatRsp) {
            mmo::net::HeartbeatRsp rsp;
            if (rsp.ParseFromString(frame_env.payload())) {
                std::cout << "heartbeat server_time_ms=" << rsp.server_time_ms() << std::endl;
            }
        } else {
            std::cout << "[send=" << sent << "] unexpected msg_id=" << frame_env.msg_id() << std::endl;
        }

        const std::chrono::steady_clock::time_point loop_end = std::chrono::steady_clock::now();
        const std::chrono::milliseconds elapsed =
            std::chrono::duration_cast<std::chrono::milliseconds>(loop_end - begin);
        if (elapsed.count() < 100) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100 - elapsed.count()));
        }
    }

#ifdef _WIN32
    closesocket(fd);
    WSACleanup();
#else
    close(fd);
#endif
    return 0;
}
