#include "game/config/game_config_loader.h"

#include "game/common/game_utils.h"

#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <sys/types.h>

std::string BuildDefaultPlayerBornXml(uint32_t hp,
                                      uint32_t atk,
                                      uint32_t def,
                                      uint32_t level,
                                      uint64_t exp,
                                      uint32_t move_time_limit_ms) {
    std::ostringstream os;
    os << "<player_born>\n"
       << "  <life>" << hp << "</life>\n"
       << "  <attack>" << atk << "</attack>\n"
       << "  <defense>" << def << "</defense>\n"
       << "  <level>" << level << "</level>\n"
       << "  <exp>" << exp << "</exp>\n"
       << "  <move_time_limit_ms>" << move_time_limit_ms << "</move_time_limit_ms>\n"
       << "</player_born>\n";
    return os.str();
}

bool EnsureAndLoadPlayerBornConfig(const char* config_dir,
                                   const char* player_born_file,
                                   const PlayerBornConfig& defaults,
                                   PlayerBornConfig* out_config,
                                   std::string* out_error) {
    if (!out_config) {
        if (out_error) *out_error = "out_config is null";
        return false;
    }
    mkdir(config_dir, 0755);
    std::ifstream in(player_born_file);
    if (!in.good()) {
        std::ofstream out(player_born_file, std::ios::out | std::ios::trunc);
        if (!out.good()) {
            if (out_error) *out_error = std::string("failed to create: ") + player_born_file;
            return false;
        }
        out << BuildDefaultPlayerBornXml(
            defaults.hp, defaults.atk, defaults.def, defaults.level, defaults.exp, defaults.move_time_limit_ms);
    }
    std::ifstream cfg(player_born_file);
    if (!cfg.good()) {
        if (out_error) *out_error = std::string("failed to read: ") + player_born_file;
        return false;
    }
    std::ostringstream oss;
    oss << cfg.rdbuf();
    const std::string xml = oss.str();
    out_config->hp = static_cast<uint32_t>(ParseXmlUint64(xml, "life", defaults.hp));
    out_config->atk = static_cast<uint32_t>(ParseXmlUint64(xml, "attack", defaults.atk));
    out_config->def = static_cast<uint32_t>(ParseXmlUint64(xml, "defense", defaults.def));
    out_config->level = static_cast<uint32_t>(ParseXmlUint64(xml, "level", defaults.level));
    out_config->exp = ParseXmlUint64(xml, "exp", defaults.exp);
    out_config->move_time_limit_ms =
        static_cast<uint32_t>(ParseXmlUint64(xml, "move_time_limit_ms", defaults.move_time_limit_ms));
    return true;
}

bool EnsureAndReadTextFile(const char* file_path,
                           const std::string& default_text,
                           std::string* out_text,
                           std::string* out_error) {
    if (!out_text) {
        if (out_error) *out_error = "out_text is null";
        return false;
    }
    std::ifstream in(file_path);
    if (!in.good()) {
        std::ofstream out(file_path, std::ios::out | std::ios::trunc);
        if (!out.good()) {
            if (out_error) *out_error = std::string("failed to create: ") + file_path;
            return false;
        }
        out << default_text;
    }
    std::ifstream read_back(file_path);
    if (!read_back.good()) {
        if (out_error) *out_error = std::string("failed to read: ") + file_path;
        return false;
    }
    std::ostringstream oss;
    oss << read_back.rdbuf();
    *out_text = oss.str();
    return true;
}
