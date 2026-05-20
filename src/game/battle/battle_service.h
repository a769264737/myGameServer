#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "messages.pb.h"

namespace battle_service {

struct BattleCatUnit {
    std::string id;
    uint32_t hp;
    uint32_t hp_max;
    uint32_t agility;
    uint32_t def;
    uint32_t fire;
    uint32_t water;
    uint32_t wood;
    uint32_t earth;
    uint32_t light;
    uint32_t dark;
    uint32_t turn_shield;

    bool Alive() const { return hp > 0; }
    uint32_t ElementPower(uint32_t orb_id) const;
};

struct TurnCalcResult {
    uint32_t cleared_total;
    uint32_t heal_cleared;
    uint32_t shield_cleared;
    uint32_t attack_cleared;
    uint32_t combo_count;
    uint64_t player_damage;
    uint32_t shield_gained;
    uint32_t healed_hp;
    uint32_t player_hp_after_heal;
    uint32_t monster_hp_after_damage;
    std::vector<uint64_t> cat_damage;
    std::vector<uint32_t> cat_heal;
    std::vector<uint32_t> cat_shield_gain;
    uint32_t cleared_by_orb[16];
};

bool ValidateAndApplyPath(std::vector<uint32_t>* board_orbs,
                          uint32_t board_width,
                          uint32_t board_height,
                          const std::vector<mmo::net::BattleOrbPos>& path,
                          std::string* out_reason);

uint32_t SumAliveAgilityMs(const std::vector<BattleCatUnit>& party);

TurnCalcResult ResolveBoardPartyTurn(std::vector<uint32_t>* board_orbs,
                                     uint32_t board_width,
                                     uint32_t board_height,
                                     std::vector<BattleCatUnit>* party,
                                     uint32_t active_cat_index,
                                     uint32_t heal_orb_color,
                                     uint32_t heal_per_orb,
                                     uint32_t shield_orb_color,
                                     uint32_t shield_per_orb,
                                     uint32_t monster_hp);

size_t PickRandomAliveCatIndex(const std::vector<BattleCatUnit>& party);

void ApplyMonsterHitToCat(BattleCatUnit* cat,
                          uint32_t monster_atk,
                          uint32_t* out_blocked,
                          uint32_t* out_hp_damage);

bool AllPartyDead(const std::vector<BattleCatUnit>& party);

BattleCatUnit CatFromSnap(const mmo::net::BattleCatSnap& snap);

void FillCatSnap(const BattleCatUnit& cat, mmo::net::BattleCatSnap* snap);

} // namespace battle_service
