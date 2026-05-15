#pragma once

#include <cstdint>
#include <vector>

#include "messages.pb.h"

namespace battle_service {

struct TurnCalcResult {
    uint32_t cleared_total;
    uint32_t heal_cleared;
    uint32_t combo_count;
    uint64_t player_damage;
    uint32_t healed_hp;
    uint32_t player_hp_after_heal;
    uint32_t monster_hp_after_damage;
};

bool ValidateAndApplyPath(std::vector<uint32_t>* board_orbs,
                          uint32_t board_width,
                          uint32_t board_height,
                          const std::vector<mmo::net::BattleOrbPos>& path,
                          std::string* out_reason);

TurnCalcResult ResolveBoardAndDamage(std::vector<uint32_t>* board_orbs,
                                     uint32_t board_width,
                                     uint32_t board_height,
                                     uint32_t player_atk,
                                     uint32_t heal_orb_color,
                                     uint32_t heal_per_orb,
                                     uint32_t player_hp,
                                     uint32_t player_hp_max,
                                     uint32_t monster_hp,
                                     uint32_t max_orb_color);

} // namespace battle_service
