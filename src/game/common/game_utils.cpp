#include "game/common/game_utils.h"

#include <chrono>
#include <cctype>
#include <ctime>
#include <random>
#include <sstream>

uint64_t ParseXmlUint64(const std::string& xml, const std::string& tag, uint64_t fallback) {
    const std::string open_tag = "<" + tag + ">";
    const std::string close_tag = "</" + tag + ">";
    const std::string::size_type begin = xml.find(open_tag);
    if (begin == std::string::npos) {
        return fallback;
    }
    const std::string::size_type end = xml.find(close_tag, begin + open_tag.size());
    if (end == std::string::npos || end <= begin + open_tag.size()) {
        return fallback;
    }
    const std::string value = xml.substr(begin + open_tag.size(), end - (begin + open_tag.size()));
    std::istringstream iss(value);
    uint64_t out = fallback;
    iss >> out;
    if (!iss.fail()) {
        return out;
    }
    return fallback;
}

bool ParseJsonInt(const std::string& obj, const std::string& key, int* out) {
    if (!out) return false;
    const std::string pat = "\"" + key + "\"";
    const std::string::size_type k = obj.find(pat);
    if (k == std::string::npos) return false;
    const std::string::size_type c = obj.find(':', k + pat.size());
    if (c == std::string::npos) return false;
    std::string::size_type i = c + 1;
    while (i < obj.size() && std::isspace(static_cast<unsigned char>(obj[i]))) ++i;
    bool neg = false;
    if (i < obj.size() && obj[i] == '-') {
        neg = true;
        ++i;
    }
    long long val = 0;
    bool any = false;
    while (i < obj.size() && std::isdigit(static_cast<unsigned char>(obj[i]))) {
        any = true;
        val = val * 10 + static_cast<long long>(obj[i] - '0');
        ++i;
    }
    if (!any) return false;
    if (neg) val = -val;
    *out = static_cast<int>(val);
    return true;
}

bool ParseJsonString(const std::string& obj, const std::string& key, std::string* out) {
    if (!out) return false;
    const std::string pat = "\"" + key + "\"";
    const std::string::size_type k = obj.find(pat);
    if (k == std::string::npos) return false;
    const std::string::size_type c = obj.find(':', k + pat.size());
    if (c == std::string::npos) return false;
    const std::string::size_type q1 = obj.find('"', c + 1);
    if (q1 == std::string::npos) return false;
    const std::string::size_type q2 = obj.find('"', q1 + 1);
    if (q2 == std::string::npos || q2 <= q1 + 1) return false;
    *out = obj.substr(q1 + 1, q2 - (q1 + 1));
    return true;
}

std::vector<std::string> ExtractTopLevelObjectsInArrayAtKey(const std::string& json, const std::string& key) {
    std::vector<std::string> out;
    const std::string pat = "\"" + key + "\"";
    const std::string::size_type k = json.find(pat);
    if (k == std::string::npos) return out;
    const std::string::size_type lb = json.find('[', k + pat.size());
    if (lb == std::string::npos) return out;
    int arr_depth = 0;
    int obj_depth = 0;
    std::string::size_type obj_begin = std::string::npos;
    for (std::string::size_type i = lb; i < json.size(); ++i) {
        const char ch = json[i];
        if (ch == '[') {
            ++arr_depth;
            continue;
        }
        if (ch == ']') {
            --arr_depth;
            if (arr_depth <= 0) break;
            continue;
        }
        if (arr_depth <= 0) continue;
        if (ch == '{') {
            if (obj_depth == 0) obj_begin = i;
            ++obj_depth;
        } else if (ch == '}') {
            --obj_depth;
            if (obj_depth == 0 && obj_begin != std::string::npos && i >= obj_begin) {
                out.push_back(json.substr(obj_begin, i - obj_begin + 1));
                obj_begin = std::string::npos;
            }
        }
    }
    return out;
}

uint64_t NowMs() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

uint32_t RandomOrbColor(uint32_t max_orb_color) {
    static std::mt19937 rng(static_cast<uint32_t>(std::time(NULL)) + 999);
    std::uniform_int_distribution<uint32_t> dist(1, max_orb_color);
    return dist(rng);
}

uint32_t RandomBoardOrb() {
    static const uint32_t kPool[] = {1, 2, 3, 4, 5, 6, 7, 8};
    static std::mt19937 rng(static_cast<uint32_t>(std::time(NULL)) + 1001);
    std::uniform_int_distribution<size_t> dist(0, sizeof(kPool) / sizeof(kPool[0]) - 1);
    return kPool[dist(rng)];
}

std::string MonsterBattleKey(int floor, uint32_t x, uint32_t y) {
    std::ostringstream os;
    os << floor << ":" << x << ":" << y;
    return os.str();
}
