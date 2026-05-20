#include "game/battle/battle_service.h"

#include "game/common/game_utils.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace battle_service {

namespace {

const uint32_t kCatDamagePerPoint = 10;
const uint32_t kHpPerHpStat = 20;

bool IsElementOrb(uint32_t id) {
    return id >= 1 && id <= 6;
}

void ClampBoardOrbValues(std::vector<uint32_t>* board_orbs) {
    if (!board_orbs) {
        return;
    }
    for (size_t i = 0; i < board_orbs->size(); ++i) {
        const uint32_t v = (*board_orbs)[i];
        if (v <= 8) {
            continue;
        }
        (*board_orbs)[i] = (v % 8) + 1;
    }
}

uint32_t HpMaxFromStat(uint32_t hp_stat) {
    return std::max(20u, hp_stat * kHpPerHpStat);
}

} // namespace

uint32_t BattleCatUnit::ElementPower(uint32_t orb_id) const {
    switch (orb_id) {
        case 1: return fire;
        case 2: return water;
        case 3: return wood;
        case 4: return earth;
        case 5: return light;
        case 6: return dark;
        default: return 0;
    }
}

BattleCatUnit CatFromSnap(const mmo::net::BattleCatSnap& snap) {
    BattleCatUnit c;
    c.id = snap.cat_id();
    if (snap.hp_max() > 0) {
        c.hp_max = snap.hp_max();
        c.hp = snap.hp() > 0 ? std::min(snap.hp(), c.hp_max) : c.hp_max;
    } else {
        const uint32_t hp_stat = snap.hp() >= 1 && snap.hp() <= 3 ? snap.hp() : 2;
        c.hp_max = HpMaxFromStat(hp_stat);
        c.hp = c.hp_max;
    }
    c.agility = std::max(1u, snap.agility() > 0 ? snap.agility() : 1u);
    c.def = snap.def_stat();
    c.fire = snap.fire();
    c.water = snap.water();
    c.wood = snap.wood();
    c.earth = snap.earth();
    c.light = snap.light();
    c.dark = snap.dark();
    c.turn_shield = snap.turn_shield();
    return c;
}

void FillCatSnap(const BattleCatUnit& cat, mmo::net::BattleCatSnap* snap) {
    if (!snap) return;
    snap->set_cat_id(cat.id);
    snap->set_hp(cat.hp);
    snap->set_hp_max(cat.hp_max);
    snap->set_agility(cat.agility);
    snap->set_def_stat(cat.def);
    snap->set_fire(cat.fire);
    snap->set_water(cat.water);
    snap->set_wood(cat.wood);
    snap->set_earth(cat.earth);
    snap->set_light(cat.light);
    snap->set_dark(cat.dark);
    snap->set_turn_shield(cat.turn_shield);
}

uint32_t SumAliveAgilityMs(const std::vector<BattleCatUnit>& party) {
    uint32_t sum = 0;
    for (size_t i = 0; i < party.size(); ++i) {
        if (party[i].Alive()) {
            sum += party[i].agility;
        }
    }
    return sum > 0 ? sum * 1000u : 1000u;
}

bool AllPartyDead(const std::vector<BattleCatUnit>& party) {
    for (size_t i = 0; i < party.size(); ++i) {
        if (party[i].Alive()) {
            return false;
        }
    }
    return true;
}

size_t PickRandomAliveCatIndex(const std::vector<BattleCatUnit>& party) {
    std::vector<size_t> alive;
    for (size_t i = 0; i < party.size(); ++i) {
        if (party[i].Alive()) {
            alive.push_back(i);
        }
    }
    if (alive.empty()) {
        return 0;
    }
    return alive[static_cast<size_t>(rand()) % alive.size()];
}

void ApplyMonsterHitToCat(BattleCatUnit* cat,
                          uint32_t monster_atk,
                          uint32_t* out_blocked,
                          uint32_t* out_hp_damage) {
    if (!cat || !cat->Alive()) {
        if (out_blocked) *out_blocked = 0;
        if (out_hp_damage) *out_hp_damage = 0;
        return;
    }
    const int md = static_cast<int>(monster_atk) - static_cast<int>(cat->def);
    const uint32_t raw = static_cast<uint32_t>(md <= 0 ? 1 : md);
    const uint32_t blocked = std::min(cat->turn_shield, raw);
    const uint32_t hp_dmg = raw - blocked;
    cat->turn_shield -= blocked;
    if (hp_dmg >= cat->hp) {
        cat->hp = 0;
    } else {
        cat->hp -= hp_dmg;
    }
    if (out_blocked) *out_blocked = blocked;
    if (out_hp_damage) *out_hp_damage = hp_dmg;
}

bool ValidateAndApplyPath(std::vector<uint32_t>* board_orbs,
                          uint32_t board_width,
                          uint32_t board_height,
                          const std::vector<mmo::net::BattleOrbPos>& path,
                          std::string* out_reason) {
    if (!board_orbs) {
        if (out_reason) *out_reason = "board missing";
        return false;
    }
    if (path.empty()) {
        if (out_reason) *out_reason = "battle path empty";
        return false;
    }
    const uint32_t w = board_width;
    const uint32_t h = board_height;
    auto idx = [w](uint32_t x, uint32_t y) { return static_cast<size_t>(y * w + x); };
    for (size_t i = 0; i < path.size(); ++i) {
        if (path[i].x() >= w || path[i].y() >= h) {
            if (out_reason) *out_reason = "path out of board";
            return false;
        }
        if (i > 0) {
            const int dx = static_cast<int>(path[i].x()) - static_cast<int>(path[i - 1].x());
            const int dy = static_cast<int>(path[i].y()) - static_cast<int>(path[i - 1].y());
            if ((std::abs(dx) + std::abs(dy)) != 1) {
                if (out_reason) *out_reason = "path must be adjacent";
                return false;
            }
        }
    }
    if (path.size() >= 2) {
        for (size_t i = 1; i < path.size(); ++i) {
            std::swap((*board_orbs)[idx(path[i - 1].x(), path[i - 1].y())],
                      (*board_orbs)[idx(path[i].x(), path[i].y())]);
        }
    }
    ClampBoardOrbValues(board_orbs);
    return true;
}

TurnCalcResult ResolveBoardPartyTurn(std::vector<uint32_t>* board_orbs,
                                     uint32_t board_width,
                                     uint32_t board_height,
                                     std::vector<BattleCatUnit>* party,
                                     uint32_t active_cat_index,
                                     uint32_t heal_orb_color,
                                     uint32_t heal_per_orb,
                                     uint32_t shield_orb_color,
                                     uint32_t shield_per_orb,
                                     uint32_t monster_hp) {
    TurnCalcResult out;
    if (!board_orbs || !party || party->empty()) {
        return out;
    }
    ClampBoardOrbValues(board_orbs);
    for (int i = 0; i < 16; ++i) {
        out.cleared_by_orb[i] = 0;
    }
    if (active_cat_index >= party->size()) {
        active_cat_index = 0;
    }

    const uint32_t w = board_width;
    const uint32_t h = board_height;
    auto idx = [w](uint32_t x, uint32_t y) { return static_cast<size_t>(y * w + x); };

    while (true) {
        std::vector<uint8_t> mark(w * h, 0);
        bool any = false;
        for (uint32_t y = 0; y < h; ++y) {
            uint32_t x = 0;
            while (x < w) {
                const uint32_t c = (*board_orbs)[idx(x, y)];
                if (c == 0) { ++x; continue; }
                uint32_t j = x + 1;
                while (j < w && (*board_orbs)[idx(j, y)] == c) ++j;
                if (j - x >= 3) {
                    any = true;
                    for (uint32_t k = x; k < j; ++k) mark[idx(k, y)] = 1;
                }
                x = j;
            }
        }
        for (uint32_t x = 0; x < w; ++x) {
            uint32_t y = 0;
            while (y < h) {
                const uint32_t c = (*board_orbs)[idx(x, y)];
                if (c == 0) { ++y; continue; }
                uint32_t j = y + 1;
                while (j < h && (*board_orbs)[idx(x, j)] == c) ++j;
                if (j - y >= 3) {
                    any = true;
                    for (uint32_t k = y; k < j; ++k) mark[idx(x, k)] = 1;
                }
                y = j;
            }
        }
        if (!any) break;
        ++out.combo_count;
        for (size_t i = 0; i < mark.size(); ++i) {
            if (!mark[i]) continue;
            const uint32_t orb = (*board_orbs)[i];
            ++out.cleared_total;
            if (orb > 0 && orb < 16) {
                out.cleared_by_orb[orb]++;
            }
            if (orb == heal_orb_color) {
                ++out.heal_cleared;
            } else if (orb == shield_orb_color) {
                ++out.shield_cleared;
            } else if (IsElementOrb(orb)) {
                ++out.attack_cleared;
            }
            (*board_orbs)[i] = 0;
        }
        for (uint32_t x = 0; x < w; ++x) {
            int write_y = static_cast<int>(h) - 1;
            for (int y = static_cast<int>(h) - 1; y >= 0; --y) {
                const uint32_t v = (*board_orbs)[idx(x, static_cast<uint32_t>(y))];
                if (v != 0) {
                    (*board_orbs)[idx(x, static_cast<uint32_t>(write_y))] = v;
                    --write_y;
                }
            }
            while (write_y >= 0) {
                (*board_orbs)[idx(x, static_cast<uint32_t>(write_y))] = RandomBoardOrb();
                --write_y;
            }
        }
    }

    out.cat_damage.resize(party->size(), 0);
    out.cat_heal.resize(party->size(), 0);
    out.cat_shield_gain.resize(party->size(), 0);

    for (size_t ci = 0; ci < party->size(); ++ci) {
        BattleCatUnit& cat = (*party)[ci];
        if (!cat.Alive()) {
            continue;
        }
        uint64_t dmg = 0;
        for (uint32_t e = 1; e <= 6; ++e) {
            const uint32_t cnt = out.cleared_by_orb[e];
            if (cnt == 0) continue;
            dmg += static_cast<uint64_t>(cnt) * cat.ElementPower(e) * kCatDamagePerPoint;
        }
        out.cat_damage[ci] = dmg;
        out.player_damage += dmg;
    }

    if (out.player_damage >= monster_hp) {
        out.monster_hp_after_damage = 0;
    } else {
        out.monster_hp_after_damage = monster_hp - static_cast<uint32_t>(out.player_damage);
    }

    BattleCatUnit* active = &(*party)[active_cat_index];
    if (active->Alive()) {
        if (out.heal_cleared > 0) {
            const uint32_t heal_amt = out.heal_cleared * heal_per_orb;
            const uint32_t before = active->hp;
            active->hp = std::min(active->hp_max, active->hp + heal_amt);
            out.cat_heal[active_cat_index] = active->hp - before;
            out.healed_hp = out.cat_heal[active_cat_index];
        }
        if (out.shield_cleared > 0) {
            const uint32_t gain = out.shield_cleared * shield_per_orb;
            active->turn_shield = std::min(active->turn_shield + gain, 9999u);
            out.cat_shield_gain[active_cat_index] = gain;
            out.shield_gained = gain;
        }
    }

    out.cleared_total = std::min(out.cleared_total, board_width * board_height * 32u);
    out.player_damage = std::min(out.player_damage, static_cast<uint64_t>(999999));

    return out;
}

} // namespace battle_service
