#pragma once

#include <cstdint>

namespace movement_service {

bool ResolveNextGridPos(uint32_t input_bits,
                        uint32_t cur_x,
                        uint32_t cur_y,
                        uint32_t grid_size,
                        int* out_next_x,
                        int* out_next_y);

bool IsInBounds(int x, int y, uint32_t grid_size);

} // namespace movement_service
