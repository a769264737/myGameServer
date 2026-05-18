#pragma once

#include <string>

bool PlatformSetEnv(const char* name, const char* value);
bool PlatformMkdir(const char* path);
bool RunPythonScript(const std::string& script, std::string* output, int* exit_code);
