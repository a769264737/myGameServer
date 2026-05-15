#include "game/movement/movement_service.h"

namespace movement_service {

bool ResolveNextGridPos(uint32_t input_bits,
                        uint32_t cur_x,
                        uint32_t cur_y,
                        uint32_t grid_size,
                        int* out_next_x,
                        int* out_next_y) {
    if (!out_next_x || !out_next_y) {
        return false;
    }
    int next_x = static_cast<int>(cur_x);
    int next_y = static_cast<int>(cur_y);
    if (input_bits == 1) {
        next_y -= 1;
    } else if (input_bits == 2) {
        next_y += 1;
    } else if (input_bits == 3) {
        next_x -= 1;
    } else if (input_bits == 4) {
        next_x += 1;
    } else {
        return false;
    }
    if (!IsInBounds(next_x, next_y, grid_size)) {
        return false;
    }
    *out_next_x = next_x;
    *out_next_y = next_y;
    return true;
}

bool IsInBounds(int x, int y, uint32_t grid_size) {
    return x >= 0 && y >= 0 &&
           x < static_cast<int>(grid_size) &&
           y < static_cast<int>(grid_size);
}

} // namespace movement_service
