#pragma once

#include "messages.pb.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mmo::game {

struct BattleState {
    int32_t floor = 1;
    uint32_t monster_x = 0;
    uint32_t monster_y = 0;
    std::string monster_name;
    uint32_t monster_hp = 0;
    uint32_t monster_hp_max = 0;
    uint32_t monster_atk = 0;
    uint32_t monster_def = 0;
    uint32_t monster_level = 0;
    uint64_t monster_exp = 0;
    uint32_t player_hp = 0;
    uint32_t player_hp_max = 0;
    uint32_t player_atk = 0;
    uint32_t player_def = 0;
    uint32_t board_width = 6;
    uint32_t board_height = 5;
    std::vector<uint32_t> board_orbs;
    uint32_t move_time_limit_ms = 6000;
    int64_t deadline_ms = 0;
};

struct OrbPos {
    int x = 0;
    int y = 0;
};

class GameState {
public:
    bool logged_in = false;
    uint64_t user_id = 0;
    std::string player_name;
    uint32_t frame_id = 1;
    int pending_move_frame_id = -1;
    int pred_x = -1;
    int pred_y = -1;

    std::vector<mmo::net::PlayerGridState> players;
    std::vector<mmo::net::MapObjectState> map_objects;

    bool in_battle = false;
    BattleState battle;
    std::vector<OrbPos> battle_path;
    bool battle_submitting = false;
    bool battle_end_pending = false;
    bool defeated_locked = false;

    std::vector<std::string> log_lines;

    void AddLog(const std::string& level, const std::string& text);
    const mmo::net::PlayerGridState* GetMyState() const;
    mmo::net::PlayerGridState GetMyStateForRender() const;
    void ResetPrediction();
    void ApplyLobby(const mmo::net::LobbyStateNtf& ntf);
    void ApplyFrame(const mmo::net::FrameUpdateNtf& ntf);
    void LeaveBattle();
};

}  // namespace mmo::game
