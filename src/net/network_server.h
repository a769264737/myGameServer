#pragma once

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "auth/mongo_auth_store.h"
#include "game/battle/battle_service.h"
#include "messages.pb.h"
#include "net/proactor/proactor_factory.h"

class NetworkServer {
public:
    explicit NetworkServer(const std::shared_ptr<MongoAuthStore>& auth_store);
    ~NetworkServer();

    bool Start(const std::string& bind_ip, uint16_t bind_port);
    void Stop();

private:
    struct PendingInput {
        socket_t fd; // used to apply movement against authoritative server state
        uint64_t user_id;
        uint32_t input_bits;
    };

    struct SessionAuth {
        bool logged_in;
        uint64_t user_id;
        std::string account;
        std::string name;
        std::string ip;
        uint32_t hp;
        uint32_t atk;
        uint32_t def;
        uint32_t level;
        uint64_t exp;
        uint32_t move_time_limit_ms;
        uint32_t grid_x;
        uint32_t grid_y;
        int floor;
        bool has_grid_pos;
        bool has_key;
        std::vector<battle_service::BattleCatUnit> adventure_party;
    };

    enum MapTileType {
        kTileEmpty = 0,
        kTileWall = 1,
        kTileDoorLocked = 2,
        kTileKey = 3,
        kTileMonster = 4,
        kTileChest = 5,
        kTileStairUp = 6,
        kTileStairDown = 7,
        kTileRespawn = 8,
        kTileBonfire = 9
    };

    struct MapTile {
        MapTileType type;
        std::string monster_name;
        uint32_t monster_hp;
        uint32_t monster_atk;
        uint32_t monster_def;
        uint32_t monster_level;
        uint64_t monster_exp;
    };

    struct BattleSession {
        bool active;
        std::string battle_key;
        int floor;
        uint32_t monster_x;
        uint32_t monster_y;
        std::string monster_name;
        uint32_t monster_hp;
        uint32_t monster_atk;
        uint32_t monster_def;
        uint32_t monster_level;
        uint64_t monster_exp;
        uint32_t board_width;
        uint32_t board_height;
        std::vector<uint32_t> board_orbs;
        uint64_t deadline_ms;
        std::vector<battle_service::BattleCatUnit> party;
        uint32_t active_cat_index;
    };

    void OnAccept(socket_t fd);
    void OnRead(socket_t fd, const std::vector<uint8_t>& bytes);
    void OnClose(socket_t fd);
    void HandleEnvelope(socket_t fd, const mmo::net::Envelope& envelope);
    void HandleLogin(socket_t fd, const mmo::net::Envelope& envelope);
    void HandleSetName(socket_t fd, const mmo::net::Envelope& envelope);
    void HandleResetPlayer(socket_t fd, const mmo::net::Envelope& envelope);
    void FrameLoop();
    void BroadcastFrame(uint32_t frame_id, const std::vector<PendingInput>& inputs);
    void BroadcastLobbyStateLocked();
    bool AssignSpawnPositionLocked(socket_t fd);
    bool AssignSpawnPositionOnFloorLocked(socket_t fd, int floor);
    bool ApplyMoveLocked(socket_t fd, uint32_t input_bits);
    bool IsCellOccupiedLocked(uint32_t x, uint32_t y, int floor, socket_t ignore_fd) const;
    std::vector<mmo::net::PlayerGridState> BuildPlayerStatesLocked(int floor) const;
    std::vector<mmo::net::PlayerGridState> BuildSelfPlayerStateLocked(socket_t fd) const;
    std::vector<mmo::net::MapObjectState> BuildMapObjectsLocked(socket_t fd, int floor) const;
    void PersistSessionPositionLocked(socket_t fd);
    void SessionAuthToProfileLocked(const SessionAuth& auth, MongoAuthStore::PlayerProfile* profile) const;
    void FillPlayerGridStateFromAuth(const SessionAuth& auth, mmo::net::PlayerGridState* state) const;
    void EnsureSessionMapLocked(socket_t fd) const;
    void ResetSessionMapLocked(socket_t fd);
    const std::map<int, std::vector<std::vector<MapTile> > >* SessionFloorsLocked(socket_t fd) const;
    std::map<int, std::vector<std::vector<MapTile> > >* SessionFloorsMutableLocked(socket_t fd);
    bool LoadMapConfig();
    bool IsMapBlockedForSpawnLocked(socket_t fd, uint32_t x, uint32_t y, int floor) const;
    bool FindRespawnPositionOnFloorLocked(socket_t fd, int floor, uint32_t* out_x, uint32_t* out_y) const;
    bool TryHandleMapInteractionLocked(socket_t fd, SessionAuth* auth, uint32_t x, uint32_t y, std::string* reject_reason);
    bool ResolveFloorTransitionLocked(socket_t fd,
                                      SessionAuth* auth,
                                      int target_floor,
                                      MapTileType from_stair_type,
                                      uint32_t from_x,
                                      uint32_t from_y,
                                      std::string* reject_reason);
    void HandleSetBattleParty(socket_t fd, const mmo::net::Envelope& envelope);
    void HandleBattleMove(socket_t fd, const mmo::net::Envelope& envelope);
    bool StartBattleLocked(socket_t fd, SessionAuth* auth, uint32_t monster_x, uint32_t monster_y);
    bool ResolveBattleTurnLocked(socket_t fd,
                                 SessionAuth* auth,
                                 BattleSession* battle,
                                 const std::vector<mmo::net::BattleOrbPos>& path);
    void SendBattleResolveLocked(socket_t fd,
                                 const BattleSession& battle,
                                 const SessionAuth& auth,
                                 bool ok,
                                 const std::string& reason,
                                 uint32_t cleared_count,
                                 uint64_t player_damage,
                                 uint32_t monster_damage,
                                 uint32_t healed_hp,
                                 uint32_t player_shield,
                                 uint32_t shield_blocked,
                                 uint32_t monster_hp_damage,
                                 uint32_t combo_count,
                                 bool battle_end,
                                 bool victory,
                                 const std::vector<battle_service::BattleCatUnit>& party,
                                 uint32_t active_cat_index,
                                 uint32_t monster_target_cat,
                                 const std::vector<uint64_t>* cat_damage = 0);
    void SendBattleEndLocked(socket_t fd, const SessionAuth& auth, bool victory, uint64_t reward_exp);
    void BroadcastBattleEventLocked(uint32_t event_type,
                                    const std::string& attacker,
                                    const std::string& target,
                                    uint64_t damage,
                                    const std::string& text);
    void SendEnvelope(socket_t fd, uint32_t msg_id, const std::string& payload);

    std::unique_ptr<IProactor> proactor_;
    std::shared_ptr<MongoAuthStore> auth_store_;
    std::map<socket_t, std::vector<uint8_t> > session_buffers_;
    std::map<socket_t, std::string> session_endpoints_;
    std::map<socket_t, SessionAuth> session_auth_;
    std::map<socket_t, BattleSession> battle_sessions_;
    std::map<uint32_t, std::vector<PendingInput> > pending_frame_inputs_;
    std::mutex mutex_;
    std::thread frame_thread_;
    bool running_;
    uint32_t next_frame_id_;
    uint32_t init_hp_;
    uint32_t init_atk_;
    uint32_t init_def_;
    uint32_t init_level_;
    uint64_t init_exp_;
    uint32_t init_move_time_limit_ms_;
    std::map<int, std::vector<std::vector<MapTile> > > map_template_;
    mutable std::map<socket_t, std::map<int, std::vector<std::vector<MapTile> > > > session_maps_;
};
