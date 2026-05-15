#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

namespace frame_sync_service {

template <typename PendingInputT, typename LogFn>
std::vector<PendingInputT> PopAndDropLateInputs(std::map<uint32_t, std::vector<PendingInputT> >* pending_inputs,
                                                uint32_t frame_id,
                                                const LogFn& log_fn) {
    std::vector<PendingInputT> inputs;
    if (!pending_inputs) {
        return inputs;
    }
    typename std::map<uint32_t, std::vector<PendingInputT> >::iterator it = pending_inputs->find(frame_id);
    if (it != pending_inputs->end()) {
        inputs.swap(it->second);
        pending_inputs->erase(it);
    }
    while (!pending_inputs->empty() && pending_inputs->begin()->first < frame_id) {
        const uint32_t dropped_frame = pending_inputs->begin()->first;
        const std::vector<PendingInputT> dropped_inputs = pending_inputs->begin()->second;
        log_fn(frame_id, dropped_frame, dropped_inputs);
        pending_inputs->erase(pending_inputs->begin());
    }
    return inputs;
}

template <typename PendingInputT>
void SortInputsByUser(std::vector<PendingInputT>* inputs) {
    if (!inputs) {
        return;
    }
    std::sort(inputs->begin(), inputs->end(),
              [](const PendingInputT& a, const PendingInputT& b) {
                  return a.user_id < b.user_id;
              });
}

} // namespace frame_sync_service
