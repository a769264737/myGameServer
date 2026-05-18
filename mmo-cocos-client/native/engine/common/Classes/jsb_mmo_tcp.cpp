#include "MmoTcpSocket.h"

#include "bindings/sebind/sebind.h"
#include "cocos/bindings/jswrapper/SeApi.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <cstdlib>
#include <cstring>
#include <string>

namespace {

#ifdef _WIN32
bool CopyUtf8ToClipboard(const std::string& utf8) {
    if (utf8.empty()) {
        return false;
    }
    const int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (wlen <= 0) {
        return false;
    }
    std::wstring wide(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &wide[0], wlen);

    if (!OpenClipboard(nullptr)) {
        return false;
    }
    EmptyClipboard();
    const size_t bytes = static_cast<size_t>(wlen) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!mem) {
        CloseClipboard();
        return false;
    }
    void* locked = GlobalLock(mem);
    if (!locked) {
        GlobalFree(mem);
        CloseClipboard();
        return false;
    }
    memcpy(locked, wide.c_str(), bytes);
    GlobalUnlock(mem);
    const bool ok = SetClipboardData(CF_UNICODETEXT, mem) != nullptr;
    CloseClipboard();
    return ok;
}

std::string GetDesktopLogPath() {
    const char* user = std::getenv("USERPROFILE");
    if (user != nullptr && user[0] != '\0') {
        return std::string(user) + "\\Desktop\\mmo_game.log";
    }
    return "";
}

bool OpenFileInNotepad(const std::string& path) {
    if (path.empty()) {
        return false;
    }
    const HINSTANCE r = ShellExecuteA(nullptr, "open", "notepad.exe", path.c_str(), nullptr, SW_SHOW);
    return reinterpret_cast<uintptr_t>(r) > 32;
}
#endif

MmoTcpSocket g_tcp;

struct MmoTcpApi {};

bool TcpConnect(const std::string& host, uint16_t port) {
    return g_tcp.Connect(host, port);
}

void TcpClose() {
    g_tcp.Close();
}

bool TcpIsConnected() {
    return g_tcp.IsConnected();
}

bool jsb_tcp_send(se::State& s) {
    const auto& args = s.args();
    if (args.empty() || !args[0].isObject()) {
        return false;
    }
    se::Object* obj = args[0].toObject();
    uint8_t* data = nullptr;
    size_t len = 0;
    if (!obj->getArrayBufferData(&data, &len) || data == nullptr) {
        return false;
    }
    const bool ok = g_tcp.Send(data, len);
    s.rval().setBoolean(ok);
    return true;
}
SE_BIND_FUNC(jsb_tcp_send)

bool jsb_tcp_poll(se::State& s) {
    const std::vector<std::vector<uint8_t>> packets = g_tcp.PollPackets();
    se::HandleObject arr(se::Object::createArrayObject(static_cast<uint32_t>(packets.size())));
    for (size_t i = 0; i < packets.size(); ++i) {
        const auto& pkt = packets[i];
        se::HandleObject ab(
            se::Object::createArrayBufferObject(const_cast<uint8_t*>(pkt.data()), pkt.size()));
        arr->setArrayElement(static_cast<uint32_t>(i), se::Value(ab));
    }
    s.rval().setObject(arr);
    return true;
}
SE_BIND_FUNC(jsb_tcp_poll)

bool jsb_copy_text(se::State& s) {
    const auto& args = s.args();
    if (args.empty() || !args[0].isString()) {
        return false;
    }
#ifdef _WIN32
    const bool ok = CopyUtf8ToClipboard(args[0].toStringForce());
    s.rval().setBoolean(ok);
#else
    s.rval().setBoolean(false);
#endif
    return true;
}
SE_BIND_FUNC(jsb_copy_text)

bool jsb_desktop_log_path(se::State& s) {
#ifdef _WIN32
    s.rval().setString(GetDesktopLogPath());
#else
    s.rval().setString("");
#endif
    return true;
}
SE_BIND_FUNC(jsb_desktop_log_path)

bool jsb_open_log_file(se::State& s) {
    std::string path;
    const auto& args = s.args();
    if (!args.empty() && args[0].isString()) {
        path = args[0].toStringForce();
    }
#ifdef _WIN32
    if (path.empty()) {
        path = GetDesktopLogPath();
    }
    const bool ok = OpenFileInNotepad(path);
    s.rval().setBoolean(ok);
#else
    s.rval().setBoolean(false);
#endif
    return true;
}
SE_BIND_FUNC(jsb_open_log_file)

}  // namespace

bool jsb_register_mmo_tcp(se::Object* globalThis) {
    sebind::class_<MmoTcpApi> api("MmoTcp");
    api.staticFunction("connect", &TcpConnect)
        .staticFunction("close", &TcpClose)
        .staticFunction("isConnected", &TcpIsConnected)
        .staticFunction("send", &jsb_tcp_send)
        .staticFunction("poll", &jsb_tcp_poll)
        .staticFunction("copyText", &jsb_copy_text)
        .staticFunction("getDesktopLogPath", &jsb_desktop_log_path)
        .staticFunction("openLogFile", &jsb_open_log_file)
        .install(globalThis);
    return true;
}
