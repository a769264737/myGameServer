#include "auth/mongo_auth_store.h"

#include "common/platform_utils.h"

#include <cstdlib>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <vector>

namespace {

const char* kMongoInitScript =
    "import os\n"
    "from pymongo import MongoClient\n"
    "uri = os.environ.get('MMO_MONGO_URI', 'mongodb://127.0.0.1:27017')\n"
    "db_name = os.environ.get('MMO_MONGO_DB', 'game')\n"
    "try:\n"
    "    client = MongoClient(uri)\n"
    "    db = client[db_name]\n"
    "    client.admin.command('ping')\n"
    "    print('OK')\n"
    "except Exception:\n"
    "    print('ERR')\n";

const char* kMongoLoginScript =
    "import os\n"
    "import random\n"
    "import time\n"
    "from pymongo import MongoClient\n"
    "from pymongo.errors import DuplicateKeyError\n"
    "uri = os.environ['MMO_MONGO_URI']\n"
    "db_name = os.environ['MMO_MONGO_DB']\n"
    "account = os.environ['MMO_ACCOUNT']\n"
    "password = os.environ['MMO_PASSWORD']\n"
    "try:\n"
    "    client = MongoClient(uri)\n"
    "    db = client[db_name]\n"
    "    col = db.users\n"
    "    doc = col.find_one({'account': account})\n"
    "    if doc is None:\n"
    "        user_id = int(time.time()) * 1000000 + random.randint(1, 999999)\n"
    "        try:\n"
    "            col.insert({'_id': user_id, 'account': account, 'password': password, 'created_at': int(time.time())})\n"
    "            print('OK|1|%d' % user_id)\n"
    "        except DuplicateKeyError:\n"
    "            doc = col.find_one({'account': account})\n"
    "            if doc and doc.get('password') == password:\n"
    "                print('OK|0|%d' % int(doc.get('_id', 0)))\n"
    "            else:\n"
    "                print('ERR|0|0|password mismatch')\n"
    "    else:\n"
    "        if doc.get('password') != password:\n"
    "            print('ERR|0|0|password mismatch')\n"
    "        else:\n"
    "            print('OK|0|%d' % int(doc.get('_id', 0)))\n"
    "except Exception:\n"
    "    print('ERR|0|0|mongo unavailable')\n";

const char* kMongoProfileScript =
    "import os\n"
    "from pymongo import MongoClient\n"
    "uri = os.environ['MMO_MONGO_URI']\n"
    "db_name = os.environ['MMO_MONGO_DB']\n"
    "uid = int(os.environ['MMO_USER_ID'])\n"
    "d_name = os.environ.get('MMO_DEF_NAME', '')\n"
    "d_hp = int(os.environ.get('MMO_DEF_HP', '100'))\n"
    "d_atk = int(os.environ.get('MMO_DEF_ATK', '20'))\n"
    "d_def = int(os.environ.get('MMO_DEF_DEF', '10'))\n"
    "d_level = int(os.environ.get('MMO_DEF_LEVEL', '1'))\n"
    "d_exp = int(os.environ.get('MMO_DEF_EXP', '0'))\n"
    "try:\n"
    "    client = MongoClient(uri)\n"
    "    col = client[db_name].users\n"
    "    doc = col.find_one({'_id': uid})\n"
    "    if doc is None:\n"
    "        print('ERR|user not found')\n"
    "    else:\n"
    "        name = str(doc.get('name') or d_name)\n"
    "        hp = int(doc.get('hp', d_hp))\n"
    "        atk = int(doc.get('atk', d_atk))\n"
    "        defense = int(doc.get('def', d_def))\n"
    "        level = int(doc.get('level', d_level))\n"
    "        exp = int(doc.get('exp', d_exp))\n"
    "        grid_x = int(doc.get('grid_x', 0))\n"
    "        grid_y = int(doc.get('grid_y', 0))\n"
    "        floor = int(doc.get('floor', 1))\n"
    "        has_grid_pos = 1 if doc.get('has_grid_pos') else 0\n"
    "        col.update({'_id': uid}, {'$set': {\n"
    "            'name': name,\n"
    "            'hp': hp,\n"
    "            'atk': atk,\n"
    "            'def': defense,\n"
    "            'level': level,\n"
    "            'exp': exp,\n"
    "            'grid_x': grid_x,\n"
    "            'grid_y': grid_y,\n"
    "            'floor': floor,\n"
    "            'has_grid_pos': bool(has_grid_pos)\n"
    "        }})\n"
    "        print('OK|%s|%d|%d|%d|%d|%d|%d|%d|%d|%d' % (name.replace('|','_'), hp, atk, defense, level, exp, grid_x, grid_y, floor, has_grid_pos))\n"
    "except Exception:\n"
    "    print('ERR|mongo unavailable')\n";

const char* kMongoSetNameScript =
    "import os\n"
    "from pymongo import MongoClient\n"
    "uri = os.environ['MMO_MONGO_URI']\n"
    "db_name = os.environ['MMO_MONGO_DB']\n"
    "uid = int(os.environ['MMO_USER_ID'])\n"
    "new_name = os.environ['MMO_NEW_NAME']\n"
    "try:\n"
    "    client = MongoClient(uri)\n"
    "    col = client[db_name].users\n"
    "    ret = col.update({'_id': uid}, {'$set': {'name': new_name}})\n"
    "    if int(ret.get('n', 0)) == 0:\n"
    "        print('ERR|user not found')\n"
    "    else:\n"
    "        print('OK')\n"
    "except Exception:\n"
    "    print('ERR|mongo unavailable')\n";

const char* kMongoUpdateProfileScript =
    "import os\n"
    "from pymongo import MongoClient\n"
    "uri = os.environ['MMO_MONGO_URI']\n"
    "db_name = os.environ['MMO_MONGO_DB']\n"
    "uid = int(os.environ['MMO_USER_ID'])\n"
    "name = os.environ.get('MMO_PROFILE_NAME', '')\n"
    "hp = int(os.environ.get('MMO_PROFILE_HP', '0'))\n"
    "atk = int(os.environ.get('MMO_PROFILE_ATK', '0'))\n"
    "defense = int(os.environ.get('MMO_PROFILE_DEF', '0'))\n"
    "level = int(os.environ.get('MMO_PROFILE_LEVEL', '0'))\n"
    "exp = int(os.environ.get('MMO_PROFILE_EXP', '0'))\n"
    "grid_x = int(os.environ.get('MMO_PROFILE_GRID_X', '0'))\n"
    "grid_y = int(os.environ.get('MMO_PROFILE_GRID_Y', '0'))\n"
    "floor = int(os.environ.get('MMO_PROFILE_FLOOR', '1'))\n"
    "has_grid_pos = int(os.environ.get('MMO_PROFILE_HAS_GRID_POS', '0'))\n"
    "try:\n"
    "    client = MongoClient(uri)\n"
    "    col = client[db_name].users\n"
    "    ret = col.update({'_id': uid}, {'$set': {\n"
    "        'name': name,\n"
    "        'hp': hp,\n"
    "        'atk': atk,\n"
    "        'def': defense,\n"
    "        'level': level,\n"
    "        'exp': exp,\n"
    "        'grid_x': grid_x,\n"
    "        'grid_y': grid_y,\n"
    "        'floor': floor,\n"
    "        'has_grid_pos': bool(has_grid_pos)\n"
    "    }})\n"
    "    if int(ret.get('n', 0)) == 0:\n"
    "        print('ERR|user not found')\n"
    "    else:\n"
    "        print('OK')\n"
    "except Exception:\n"
    "    print('ERR|mongo unavailable')\n";

bool SetMongoBaseEnv(const std::string& mongo_uri, const std::string& db_name) {
    return PlatformSetEnv("MMO_MONGO_URI", mongo_uri.c_str()) &&
           PlatformSetEnv("MMO_MONGO_DB", db_name.c_str());
}

}  // namespace

namespace {

bool ShouldUseMemoryAuth() {
    const char* skip = std::getenv("MMO_SKIP_MONGO");
    return skip != NULL && skip[0] == '1';
}

}  // namespace

MongoAuthStore::MongoAuthStore(const std::string& mongo_uri, const std::string& db_name)
    : mongo_uri_(mongo_uri),
      db_name_(db_name),
      users_ns_(db_name + ".users"),
      inited_(false),
      use_memory_(false) {}

MongoAuthStore::~MongoAuthStore() {}

bool MongoAuthStore::Init(std::string* err) {
    if (inited_) {
        return true;
    }

    if (ShouldUseMemoryAuth()) {
        use_memory_ = true;
        inited_ = true;
        return true;
    }

    if (!SetMongoBaseEnv(mongo_uri_, db_name_)) {
        if (err) {
            *err = "set mongo env failed";
        }
        return false;
    }

    std::string result;
    int rc = -1;
    if (!RunPythonScript(kMongoInitScript, &result, &rc)) {
        if (err) {
            *err = "run python init failed";
        }
        return false;
    }
    if (rc != 0 || result != "OK") {
        if (err) {
            *err = "mongo init failed";
        }
        return false;
    }
    inited_ = true;
    return true;
}

bool MongoAuthStore::LoginOrRegister(const std::string& account,
                                     const std::string& password,
                                     bool* is_new_user,
                                     uint64_t* user_id,
                                     std::string* reason) {
    if (use_memory_) {
        if (account.empty()) {
            if (reason) *reason = "account is empty";
            return false;
        }
        if (password.empty()) {
            if (reason) *reason = "password is empty";
            return false;
        }
        std::map<std::string, UserRecord>::iterator it = memory_users_.find(account);
        if (it == memory_users_.end()) {
            UserRecord record;
            record.user_id = MakeUserId();
            record.account = account;
            record.password = password;
            memory_users_[account] = record;
            if (is_new_user) *is_new_user = true;
            if (user_id) *user_id = record.user_id;
            if (reason) *reason = "";
            return true;
        }
        if (it->second.password != password) {
            if (reason) *reason = "password mismatch";
            return false;
        }
        if (is_new_user) *is_new_user = false;
        if (user_id) *user_id = it->second.user_id;
        if (reason) *reason = "";
        return true;
    }

    if (account.empty()) {
        if (reason) {
            *reason = "account is empty";
        }
        return false;
    }
    if (password.empty()) {
        if (reason) {
            *reason = "password is empty";
        }
        return false;
    }

    if (!SetMongoBaseEnv(mongo_uri_, db_name_) ||
        !PlatformSetEnv("MMO_ACCOUNT", account.c_str()) ||
        !PlatformSetEnv("MMO_PASSWORD", password.c_str())) {
        if (reason) {
            *reason = "set mongo env failed";
        }
        return false;
    }

    std::string line;
    int rc = -1;
    if (!RunPythonScript(kMongoLoginScript, &line, &rc)) {
        if (reason) {
            *reason = "run python login failed";
        }
        return false;
    }
    if (rc != 0 || line.empty()) {
        if (reason) {
            *reason = "mongo login script failed";
        }
        return false;
    }

    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string part;
    while (std::getline(ss, part, '|')) {
        parts.push_back(part);
    }
    if (parts.size() < 3) {
        if (reason) {
            *reason = "invalid mongo login result";
        }
        return false;
    }

    if (parts[0] != "OK") {
        if (reason) {
            *reason = (parts.size() >= 4 && !parts[3].empty()) ? parts[3] : "login failed";
        }
        return false;
    }

    if (is_new_user) {
        *is_new_user = (parts[1] == "1");
    }
    if (user_id) {
        *user_id = static_cast<uint64_t>(strtoull(parts[2].c_str(), NULL, 10));
    }
    if (reason) {
        *reason = "";
    }
    return true;
}

bool MongoAuthStore::LoadPlayerProfile(uint64_t user_id,
                                       const PlayerProfile& defaults,
                                       PlayerProfile* out,
                                       std::string* reason) {
    if (use_memory_) {
        if (!out) {
            if (reason) *reason = "out profile is null";
            return false;
        }
        std::map<uint64_t, PlayerProfile>::iterator it = memory_profiles_.find(user_id);
        if (it == memory_profiles_.end()) {
            memory_profiles_[user_id] = defaults;
            *out = defaults;
        } else {
            *out = it->second;
        }
        if (reason) *reason = "";
        return true;
    }

    if (!out) {
        if (reason) {
            *reason = "out profile is null";
        }
        return false;
    }

    char user_id_buf[64];
    snprintf(user_id_buf, sizeof(user_id_buf), "%llu", static_cast<unsigned long long>(user_id));
    char hp_buf[32];
    char atk_buf[32];
    char def_buf[32];
    char level_buf[32];
    char exp_buf[64];
    snprintf(hp_buf, sizeof(hp_buf), "%u", defaults.hp);
    snprintf(atk_buf, sizeof(atk_buf), "%u", defaults.atk);
    snprintf(def_buf, sizeof(def_buf), "%u", defaults.def);
    snprintf(level_buf, sizeof(level_buf), "%u", defaults.level);
    snprintf(exp_buf, sizeof(exp_buf), "%llu", static_cast<unsigned long long>(defaults.exp));

    if (!SetMongoBaseEnv(mongo_uri_, db_name_) ||
        !PlatformSetEnv("MMO_USER_ID", user_id_buf) ||
        !PlatformSetEnv("MMO_DEF_NAME", defaults.name.c_str()) ||
        !PlatformSetEnv("MMO_DEF_HP", hp_buf) ||
        !PlatformSetEnv("MMO_DEF_ATK", atk_buf) ||
        !PlatformSetEnv("MMO_DEF_DEF", def_buf) ||
        !PlatformSetEnv("MMO_DEF_LEVEL", level_buf) ||
        !PlatformSetEnv("MMO_DEF_EXP", exp_buf)) {
        if (reason) {
            *reason = "set mongo env failed";
        }
        return false;
    }

    std::string line;
    int rc = -1;
    if (!RunPythonScript(kMongoProfileScript, &line, &rc)) {
        if (reason) {
            *reason = "run python profile failed";
        }
        return false;
    }
    if (rc != 0 || line.empty()) {
        if (reason) {
            *reason = "mongo profile script failed";
        }
        return false;
    }

    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string part;
    while (std::getline(ss, part, '|')) {
        parts.push_back(part);
    }
    if (parts.empty() || parts[0] != "OK" || parts.size() < 7) {
        if (reason) {
            if (parts.size() >= 2) {
                *reason = parts[1];
            } else {
                *reason = "invalid mongo profile result";
            }
        }
        return false;
    }

    out->name = parts[1];
    out->hp = static_cast<uint32_t>(strtoul(parts[2].c_str(), NULL, 10));
    out->atk = static_cast<uint32_t>(strtoul(parts[3].c_str(), NULL, 10));
    out->def = static_cast<uint32_t>(strtoul(parts[4].c_str(), NULL, 10));
    out->level = static_cast<uint32_t>(strtoul(parts[5].c_str(), NULL, 10));
    out->exp = static_cast<uint64_t>(strtoull(parts[6].c_str(), NULL, 10));
    out->grid_x = 0;
    out->grid_y = 0;
    out->floor = 1;
    out->has_grid_pos = false;
    if (parts.size() >= 11) {
        out->grid_x = static_cast<uint32_t>(strtoul(parts[7].c_str(), NULL, 10));
        out->grid_y = static_cast<uint32_t>(strtoul(parts[8].c_str(), NULL, 10));
        out->floor = static_cast<int>(strtol(parts[9].c_str(), NULL, 10));
        out->has_grid_pos = (strtoul(parts[10].c_str(), NULL, 10) != 0);
    }
    if (reason) {
        *reason = "";
    }
    return true;
}

bool MongoAuthStore::UpdatePlayerName(uint64_t user_id, const std::string& name, std::string* reason) {
    if (use_memory_) {
        if (name.empty()) {
            if (reason) *reason = "name is empty";
            return false;
        }
        memory_profiles_[user_id].name = name;
        if (reason) *reason = "";
        return true;
    }

    if (name.empty()) {
        if (reason) {
            *reason = "name is empty";
        }
        return false;
    }

    char user_id_buf[64];
    snprintf(user_id_buf, sizeof(user_id_buf), "%llu", static_cast<unsigned long long>(user_id));
    if (!SetMongoBaseEnv(mongo_uri_, db_name_) ||
        !PlatformSetEnv("MMO_USER_ID", user_id_buf) ||
        !PlatformSetEnv("MMO_NEW_NAME", name.c_str())) {
        if (reason) {
            *reason = "set mongo env failed";
        }
        return false;
    }

    std::string line;
    int rc = -1;
    if (!RunPythonScript(kMongoSetNameScript, &line, &rc)) {
        if (reason) {
            *reason = "run python set name failed";
        }
        return false;
    }
    if (rc != 0 || line.empty()) {
        if (reason) {
            *reason = "mongo set name script failed";
        }
        return false;
    }
    if (line != "OK") {
        if (reason) {
            const std::string prefix = "ERR|";
            if (line.find(prefix) == 0 && line.size() > prefix.size()) {
                *reason = line.substr(prefix.size());
            } else {
                *reason = "set name failed";
            }
        }
        return false;
    }
    if (reason) {
        *reason = "";
    }
    return true;
}

bool MongoAuthStore::UpdatePlayerProfile(uint64_t user_id, const PlayerProfile& profile, std::string* reason) {
    if (use_memory_) {
        memory_profiles_[user_id] = profile;
        if (reason) *reason = "";
        return true;
    }

    char user_id_buf[64];
    char hp_buf[32];
    char atk_buf[32];
    char def_buf[32];
    char level_buf[32];
    char exp_buf[64];
    char grid_x_buf[32];
    char grid_y_buf[32];
    char floor_buf[32];
    char has_grid_buf[8];
    snprintf(user_id_buf, sizeof(user_id_buf), "%llu", static_cast<unsigned long long>(user_id));
    snprintf(hp_buf, sizeof(hp_buf), "%u", profile.hp);
    snprintf(atk_buf, sizeof(atk_buf), "%u", profile.atk);
    snprintf(def_buf, sizeof(def_buf), "%u", profile.def);
    snprintf(level_buf, sizeof(level_buf), "%u", profile.level);
    snprintf(exp_buf, sizeof(exp_buf), "%llu", static_cast<unsigned long long>(profile.exp));
    snprintf(grid_x_buf, sizeof(grid_x_buf), "%u", profile.grid_x);
    snprintf(grid_y_buf, sizeof(grid_y_buf), "%u", profile.grid_y);
    snprintf(floor_buf, sizeof(floor_buf), "%d", profile.floor);
    snprintf(has_grid_buf, sizeof(has_grid_buf), "%d", profile.has_grid_pos ? 1 : 0);

    if (!SetMongoBaseEnv(mongo_uri_, db_name_) ||
        !PlatformSetEnv("MMO_USER_ID", user_id_buf) ||
        !PlatformSetEnv("MMO_PROFILE_NAME", profile.name.c_str()) ||
        !PlatformSetEnv("MMO_PROFILE_HP", hp_buf) ||
        !PlatformSetEnv("MMO_PROFILE_ATK", atk_buf) ||
        !PlatformSetEnv("MMO_PROFILE_DEF", def_buf) ||
        !PlatformSetEnv("MMO_PROFILE_LEVEL", level_buf) ||
        !PlatformSetEnv("MMO_PROFILE_EXP", exp_buf) ||
        !PlatformSetEnv("MMO_PROFILE_GRID_X", grid_x_buf) ||
        !PlatformSetEnv("MMO_PROFILE_GRID_Y", grid_y_buf) ||
        !PlatformSetEnv("MMO_PROFILE_FLOOR", floor_buf) ||
        !PlatformSetEnv("MMO_PROFILE_HAS_GRID_POS", has_grid_buf)) {
        if (reason) {
            *reason = "set mongo env failed";
        }
        return false;
    }

    std::string line;
    int rc = -1;
    if (!RunPythonScript(kMongoUpdateProfileScript, &line, &rc)) {
        if (reason) {
            *reason = "run python update profile failed";
        }
        return false;
    }
    if (rc != 0 || line.empty()) {
        if (reason) {
            *reason = "mongo update profile script failed";
        }
        return false;
    }
    if (line != "OK") {
        if (reason) {
            const std::string prefix = "ERR|";
            if (line.find(prefix) == 0 && line.size() > prefix.size()) {
                *reason = line.substr(prefix.size());
            } else {
                *reason = "update profile failed";
            }
        }
        return false;
    }
    if (reason) {
        *reason = "";
    }
    return true;
}

bool MongoAuthStore::FindByAccount(const std::string& account, UserRecord* out, std::string* err) {
    (void)account;
    (void)out;
    if (err) {
        *err = "";
    }
    return true;
}

bool MongoAuthStore::CreateUser(const std::string& account,
                                const std::string& password,
                                bool* is_new_user,
                                uint64_t* user_id,
                                std::string* err) {
    (void)account;
    (void)password;
    (void)is_new_user;
    (void)user_id;
    if (err) {
        *err = "";
    }
    return false;
}

uint64_t MongoAuthStore::MakeUserId() const {
    const uint64_t now = static_cast<uint64_t>(time(NULL));
    const uint64_t rand_part = static_cast<uint64_t>(rand() % 1000000);
    return now * 1000000ULL + rand_part;
}
