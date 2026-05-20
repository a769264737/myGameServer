#pragma once

#include <stdint.h>

#include <map>
#include <memory>
#include <string>

class MongoAuthStore {
public:
    struct PlayerProfile {
        std::string name;
        uint32_t hp;
        uint32_t atk;
        uint32_t def;
        uint32_t level;
        uint64_t exp;
        uint32_t grid_x;
        uint32_t grid_y;
        int floor;
        bool has_grid_pos;
    };

    struct UserRecord {
        uint64_t user_id;
        std::string account;
        std::string password;
    };

    MongoAuthStore(const std::string& mongo_uri, const std::string& db_name);
    ~MongoAuthStore();

    bool Init(std::string* err);
    bool LoginOrRegister(const std::string& account,
                         const std::string& password,
                         bool* is_new_user,
                         uint64_t* user_id,
                         std::string* reason);
    bool LoadPlayerProfile(uint64_t user_id,
                           const PlayerProfile& defaults,
                           PlayerProfile* out,
                           std::string* reason);
    bool UpdatePlayerName(uint64_t user_id, const std::string& name, std::string* reason);
    bool UpdatePlayerProfile(uint64_t user_id, const PlayerProfile& profile, std::string* reason);

private:
    bool FindByAccount(const std::string& account, UserRecord* out, std::string* err);
    bool CreateUser(const std::string& account,
                    const std::string& password,
                    bool* is_new_user,
                    uint64_t* user_id,
                    std::string* err);
    uint64_t MakeUserId() const;

    std::string mongo_uri_;
    std::string db_name_;
    std::string users_ns_;
    bool inited_;
    bool use_memory_;
    std::map<std::string, UserRecord> memory_users_;
    std::map<uint64_t, PlayerProfile> memory_profiles_;
};
