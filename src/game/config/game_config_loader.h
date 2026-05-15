#pragma once

#include <cstdint>
#include <string>

struct PlayerBornConfig {
    uint32_t hp;
    uint32_t atk;
    uint32_t def;
    uint32_t level;
    uint64_t exp;
    uint32_t move_time_limit_ms;
};

std::string BuildDefaultPlayerBornXml(uint32_t hp,
                                      uint32_t atk,
                                      uint32_t def,
                                      uint32_t level,
                                      uint64_t exp,
                                      uint32_t move_time_limit_ms);

bool EnsureAndLoadPlayerBornConfig(const char* config_dir,
                                   const char* player_born_file,
                                   const PlayerBornConfig& defaults,
                                   PlayerBornConfig* out_config,
                                   std::string* out_error);

bool EnsureAndReadTextFile(const char* file_path,
                           const std::string& default_text,
                           std::string* out_text,
                           std::string* out_error);
