#include "auth/mongo_auth_store.h"

#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <vector>

MongoAuthStore::MongoAuthStore(const std::string& mongo_uri, const std::string& db_name)
    : mongo_uri_(mongo_uri),
      db_name_(db_name),
      users_ns_(db_name + ".users"),
      inited_(false) {}

MongoAuthStore::~MongoAuthStore() {}

bool MongoAuthStore::Init(std::string* err) {
    if (inited_) {
        return true;
    }

    setenv("MMO_MONGO_URI", mongo_uri_.c_str(), 1);
    setenv("MMO_MONGO_DB", db_name_.c_str(), 1);
    const char* cmd =
        "python3 - <<'PY'\n"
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
        "    print('ERR')\n"
        "PY";
    FILE* fp = popen(cmd, "r");
    if (!fp) {
        if (err) {
            *err = "run python init failed";
        }
        return false;
    }
    char out[256] = {0};
    if (!fgets(out, sizeof(out), fp)) {
        out[0] = '\0';
    }
    const int rc = pclose(fp);
    std::string result(out);
    if (!result.empty() && (result[result.size() - 1] == '\n' || result[result.size() - 1] == '\r')) {
        while (!result.empty() &&
               (result[result.size() - 1] == '\n' || result[result.size() - 1] == '\r')) {
            result.resize(result.size() - 1);
        }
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

    setenv("MMO_MONGO_URI", mongo_uri_.c_str(), 1);
    setenv("MMO_MONGO_DB", db_name_.c_str(), 1);
    setenv("MMO_ACCOUNT", account.c_str(), 1);
    setenv("MMO_PASSWORD", password.c_str(), 1);

    const char* cmd =
        "python3 - <<'PY'\n"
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
        "    print('ERR|0|0|mongo unavailable')\n"
        "PY";

    FILE* fp = popen(cmd, "r");
    if (!fp) {
        if (reason) {
            *reason = "run python login failed";
        }
        return false;
    }

    char out[1024] = {0};
    if (!fgets(out, sizeof(out), fp)) {
        out[0] = '\0';
    }
    const int rc = pclose(fp);
    if (rc != 0 || out[0] == '\0') {
        if (reason) {
            *reason = "mongo login script failed";
        }
        return false;
    }

    std::string line(out);
    while (!line.empty() && (line[line.size() - 1] == '\n' || line[line.size() - 1] == '\r')) {
        line.resize(line.size() - 1);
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
    if (!out) {
        if (reason) {
            *reason = "out profile is null";
        }
        return false;
    }

    setenv("MMO_MONGO_URI", mongo_uri_.c_str(), 1);
    setenv("MMO_MONGO_DB", db_name_.c_str(), 1);

    char user_id_buf[64];
    snprintf(user_id_buf, sizeof(user_id_buf), "%llu", static_cast<unsigned long long>(user_id));
    setenv("MMO_USER_ID", user_id_buf, 1);

    setenv("MMO_DEF_NAME", defaults.name.c_str(), 1);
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
    setenv("MMO_DEF_HP", hp_buf, 1);
    setenv("MMO_DEF_ATK", atk_buf, 1);
    setenv("MMO_DEF_DEF", def_buf, 1);
    setenv("MMO_DEF_LEVEL", level_buf, 1);
    setenv("MMO_DEF_EXP", exp_buf, 1);

    const char* cmd =
        "python3 - <<'PY'\n"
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
        "        col.update({'_id': uid}, {'$set': {\n"
        "            'name': name,\n"
        "            'hp': hp,\n"
        "            'atk': atk,\n"
        "            'def': defense,\n"
        "            'level': level,\n"
        "            'exp': exp\n"
        "        }})\n"
        "        print('OK|%s|%d|%d|%d|%d|%d' % (name.replace('|','_'), hp, atk, defense, level, exp))\n"
        "except Exception:\n"
        "    print('ERR|mongo unavailable')\n"
        "PY";

    FILE* fp = popen(cmd, "r");
    if (!fp) {
        if (reason) {
            *reason = "run python profile failed";
        }
        return false;
    }
    char out_line[1024] = {0};
    if (!fgets(out_line, sizeof(out_line), fp)) {
        out_line[0] = '\0';
    }
    const int rc = pclose(fp);
    if (rc != 0 || out_line[0] == '\0') {
        if (reason) {
            *reason = "mongo profile script failed";
        }
        return false;
    }

    std::string line(out_line);
    while (!line.empty() && (line[line.size() - 1] == '\n' || line[line.size() - 1] == '\r')) {
        line.resize(line.size() - 1);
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
    if (reason) {
        *reason = "";
    }
    return true;
}

bool MongoAuthStore::UpdatePlayerName(uint64_t user_id, const std::string& name, std::string* reason) {
    if (name.empty()) {
        if (reason) {
            *reason = "name is empty";
        }
        return false;
    }

    setenv("MMO_MONGO_URI", mongo_uri_.c_str(), 1);
    setenv("MMO_MONGO_DB", db_name_.c_str(), 1);
    char user_id_buf[64];
    snprintf(user_id_buf, sizeof(user_id_buf), "%llu", static_cast<unsigned long long>(user_id));
    setenv("MMO_USER_ID", user_id_buf, 1);
    setenv("MMO_NEW_NAME", name.c_str(), 1);

    const char* cmd =
        "python3 - <<'PY'\n"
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
        "    print('ERR|mongo unavailable')\n"
        "PY";

    FILE* fp = popen(cmd, "r");
    if (!fp) {
        if (reason) {
            *reason = "run python set name failed";
        }
        return false;
    }
    char out_line[256] = {0};
    if (!fgets(out_line, sizeof(out_line), fp)) {
        out_line[0] = '\0';
    }
    const int rc = pclose(fp);
    std::string line(out_line);
    while (!line.empty() && (line[line.size() - 1] == '\n' || line[line.size() - 1] == '\r')) {
        line.resize(line.size() - 1);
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
    setenv("MMO_MONGO_URI", mongo_uri_.c_str(), 1);
    setenv("MMO_MONGO_DB", db_name_.c_str(), 1);
    char user_id_buf[64];
    char hp_buf[32];
    char atk_buf[32];
    char def_buf[32];
    char level_buf[32];
    char exp_buf[64];
    snprintf(user_id_buf, sizeof(user_id_buf), "%llu", static_cast<unsigned long long>(user_id));
    snprintf(hp_buf, sizeof(hp_buf), "%u", profile.hp);
    snprintf(atk_buf, sizeof(atk_buf), "%u", profile.atk);
    snprintf(def_buf, sizeof(def_buf), "%u", profile.def);
    snprintf(level_buf, sizeof(level_buf), "%u", profile.level);
    snprintf(exp_buf, sizeof(exp_buf), "%llu", static_cast<unsigned long long>(profile.exp));
    setenv("MMO_USER_ID", user_id_buf, 1);
    setenv("MMO_PROFILE_NAME", profile.name.c_str(), 1);
    setenv("MMO_PROFILE_HP", hp_buf, 1);
    setenv("MMO_PROFILE_ATK", atk_buf, 1);
    setenv("MMO_PROFILE_DEF", def_buf, 1);
    setenv("MMO_PROFILE_LEVEL", level_buf, 1);
    setenv("MMO_PROFILE_EXP", exp_buf, 1);

    const char* cmd =
        "python3 - <<'PY'\n"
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
        "try:\n"
        "    client = MongoClient(uri)\n"
        "    col = client[db_name].users\n"
        "    ret = col.update({'_id': uid}, {'$set': {\n"
        "        'name': name,\n"
        "        'hp': hp,\n"
        "        'atk': atk,\n"
        "        'def': defense,\n"
        "        'level': level,\n"
        "        'exp': exp\n"
        "    }})\n"
        "    if int(ret.get('n', 0)) == 0:\n"
        "        print('ERR|user not found')\n"
        "    else:\n"
        "        print('OK')\n"
        "except Exception:\n"
        "    print('ERR|mongo unavailable')\n"
        "PY";

    FILE* fp = popen(cmd, "r");
    if (!fp) {
        if (reason) {
            *reason = "run python update profile failed";
        }
        return false;
    }
    char out_line[256] = {0};
    if (!fgets(out_line, sizeof(out_line), fp)) {
        out_line[0] = '\0';
    }
    const int rc = pclose(fp);
    std::string line(out_line);
    while (!line.empty() && (line[line.size() - 1] == '\n' || line[line.size() - 1] == '\r')) {
        line.resize(line.size() - 1);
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
