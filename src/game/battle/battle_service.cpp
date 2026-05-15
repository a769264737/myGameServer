#include "game/battle/battle_service.h"

#include "game/common/game_utils.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace battle_service {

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
    return true;
}

TurnCalcResult ResolveBoardAndDamage(std::vector<uint32_t>* board_orbs,
                                     uint32_t board_width,
                                     uint32_t board_height,
                                     uint32_t player_atk,
                                     uint32_t heal_orb_color,
                                     uint32_t heal_per_orb,
                                     uint32_t player_hp,
                                     uint32_t player_hp_max,
                                     uint32_t monster_hp,
                                     uint32_t max_orb_color) {
    TurnCalcResult out;
    out.cleared_total = 0;
    out.heal_cleared = 0;
    out.combo_count = 0;
    out.player_damage = 0;
    out.healed_hp = 0;
    out.player_hp_after_heal = player_hp;
    out.monster_hp_after_damage = monster_hp;
    if (!board_orbs) return out;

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
            if (mark[i]) {
                ++out.cleared_total;
                if ((*board_orbs)[i] == heal_orb_color) ++out.heal_cleared;
                (*board_orbs)[i] = 0;
            }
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
                (*board_orbs)[idx(x, static_cast<uint32_t>(write_y))] = RandomOrbColor(max_orb_color);
                --write_y;
            }
        }
    }

    out.player_damage = static_cast<uint64_t>(out.cleared_total) * static_cast<uint64_t>(player_atk);
    if (out.player_damage >= out.monster_hp_after_damage) out.monster_hp_after_damage = 0;
    else out.monster_hp_after_damage -= static_cast<uint32_t>(out.player_damage);

    const uint64_t heal_total = static_cast<uint64_t>(out.heal_cleared) * static_cast<uint64_t>(heal_per_orb);
    const uint64_t hp_target = static_cast<uint64_t>(player_hp) + heal_total;
    out.player_hp_after_heal = static_cast<uint32_t>(std::min<uint64_t>(hp_target, player_hp_max));
    out.healed_hp = out.player_hp_after_heal > player_hp ? (out.player_hp_after_heal - player_hp) : 0;
    return out;
}

} // namespace battle_service
