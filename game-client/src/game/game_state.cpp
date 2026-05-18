#include "game/game_state.h"

#include "msg_ids.hpp"

namespace mmo::game {
namespace {

void SyncName(GameState* state) {
    for (const auto& p : state->players) {
        if (p.user_id() == state->user_id && !p.name().empty()) {
            state->player_name = p.name();
            return;
        }
    }
}

}  // namespace

void GameState::AddLog(const std::string& level, const std::string& text) {
    log_lines.push_back("[" + level + "] " + text);
    if (log_lines.size() > 80) {
        log_lines.erase(log_lines.begin());
    }
}

const mmo::net::PlayerGridState* GameState::GetMyState() const {
    for (const auto& p : players) {
        if (p.user_id() == user_id) {
            return &p;
        }
    }
    return nullptr;
}

mmo::net::PlayerGridState GameState::GetMyStateForRender() const {
    const mmo::net::PlayerGridState* base = GetMyState();
    mmo::net::PlayerGridState out;
    if (base != nullptr) {
        out = *base;
    } else {
        out.set_user_id(user_id);
        out.set_floor(1);
    }
    if (pred_x >= 0 && pred_y >= 0) {
        out.set_x(static_cast<uint32_t>(pred_x));
        out.set_y(static_cast<uint32_t>(pred_y));
    }
    return out;
}

void GameState::ResetPrediction() {
    const mmo::net::PlayerGridState* my = GetMyState();
    if (my != nullptr) {
        pred_x = static_cast<int>(my->x());
        pred_y = static_cast<int>(my->y());
    } else {
        pred_x = -1;
        pred_y = -1;
    }
}

void GameState::ApplyLobby(const mmo::net::LobbyStateNtf& ntf) {
    players.clear();
    map_objects.clear();
    for (int i = 0; i < ntf.players_size(); ++i) {
        players.push_back(ntf.players(i));
    }
    for (int i = 0; i < ntf.map_objects_size(); ++i) {
        map_objects.push_back(ntf.map_objects(i));
    }
    SyncName(this);
    ResetPrediction();
    pending_move_frame_id = -1;
}

void GameState::ApplyFrame(const mmo::net::FrameUpdateNtf& ntf) {
    const uint32_t server_frame = ntf.frame_id();
    players.clear();
    map_objects.clear();
    for (int i = 0; i < ntf.players_size(); ++i) {
        players.push_back(ntf.players(i));
    }
    for (int i = 0; i < ntf.map_objects_size(); ++i) {
        map_objects.push_back(ntf.map_objects(i));
    }
    frame_id = server_frame + mmo::msg::kInputDelayFrames;
    SyncName(this);
    ResetPrediction();
    if (pending_move_frame_id >= 0 &&
        static_cast<uint32_t>(pending_move_frame_id) == server_frame) {
        pending_move_frame_id = -1;
    }
}

void GameState::LeaveBattle() {
    in_battle = false;
    battle = BattleState();
    battle_path.clear();
    battle_submitting = false;
    battle_end_pending = false;
}

}  // namespace mmo::game
