#include "common/platform_utils.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <direct.h>
#include <errno.h>
#include <stdlib.h>
#include <windows.h>
#else
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace {

std::string TrimTrailingNewlines(std::string text) {
    while (!text.empty() &&
           (text[text.size() - 1] == '\n' || text[text.size() - 1] == '\r')) {
        text.resize(text.size() - 1);
    }
    return text;
}

std::string FirstLine(const std::string& text) {
    const std::string::size_type pos = text.find_first_of("\r\n");
    if (pos == std::string::npos) {
        return TrimTrailingNewlines(text);
    }
    return TrimTrailingNewlines(text.substr(0, pos));
}

std::string PythonExecutable() {
#ifdef _WIN32
    return "python";
#else
    return "python3";
#endif
}

bool WriteTempPythonScript(const std::string& script, std::string* script_path) {
    if (!script_path) {
        return false;
    }

    char path_buf[512] = {0};
#ifdef _WIN32
    char temp_dir[MAX_PATH] = {0};
    if (GetTempPathA(MAX_PATH, temp_dir) == 0) {
        return false;
    }
    const unsigned tick = GetTickCount();
    snprintf(path_buf, sizeof(path_buf), "%smmo_mongo_%u.py", temp_dir, tick);
#else
    snprintf(path_buf, sizeof(path_buf), "/tmp/mmo_mongo_%d.py", static_cast<int>(getpid()));
#endif

    std::ofstream out(path_buf, std::ios::out | std::ios::trunc);
    if (!out.good()) {
        return false;
    }
    out << script;
    if (!out.good()) {
        return false;
    }
    *script_path = path_buf;
    return true;
}

}  // namespace

bool PlatformSetEnv(const char* name, const char* value) {
    if (!name || !value) {
        return false;
    }
#ifdef _WIN32
    return _putenv_s(name, value) == 0;
#else
    return setenv(name, value, 1) == 0;
#endif
}

bool PlatformMkdir(const char* path) {
    if (!path || path[0] == '\0') {
        return false;
    }
#ifdef _WIN32
    const int rc = _mkdir(path);
#else
    const int rc = mkdir(path, 0755);
#endif
    return rc == 0 || errno == EEXIST;
}

bool RunPythonScript(const std::string& script, std::string* output, int* exit_code) {
    std::string script_path;
    if (!WriteTempPythonScript(script, &script_path)) {
        return false;
    }

    const std::string cmd = PythonExecutable() + " \"" + script_path + "\"";
#ifdef _WIN32
    FILE* fp = _popen(cmd.c_str(), "r");
#else
    FILE* fp = popen(cmd.c_str(), "r");
#endif
    if (!fp) {
        std::remove(script_path.c_str());
        return false;
    }

    std::ostringstream combined;
    char buf[1024] = {0};
    while (fgets(buf, sizeof(buf), fp) != NULL) {
        combined << buf;
    }
#ifdef _WIN32
    const int rc = _pclose(fp);
#else
    const int rc = pclose(fp);
#endif
    std::remove(script_path.c_str());

    if (exit_code) {
        *exit_code = rc;
    }
    if (output) {
        *output = FirstLine(combined.str());
    }
    return true;
}
