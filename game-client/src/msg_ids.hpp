#pragma once

#include <cstdint>

namespace mmo::msg {

constexpr uint32_t kHeartbeatReq = 1;
constexpr uint32_t kHeartbeatRsp = 2;
constexpr uint32_t kFrameInputReq = 3;
constexpr uint32_t kFrameUpdateNtf = 4;
constexpr uint32_t kLoginReq = 10;
constexpr uint32_t kLoginRsp = 11;
constexpr uint32_t kLobbyStateNtf = 12;
constexpr uint32_t kSetNameReq = 13;
constexpr uint32_t kSetNameRsp = 14;
constexpr uint32_t kResetPlayerReq = 15;
constexpr uint32_t kResetPlayerRsp = 16;
constexpr uint32_t kBattleMoveReq = 17;
constexpr uint32_t kBattleStartNtf = 18;
constexpr uint32_t kBattleResolveNtf = 19;
constexpr uint32_t kBattleEndNtf = 20;
constexpr uint32_t kBattleEventNtf = 21;

constexpr int kMapSize = 10;
constexpr int kInputDelayFrames = 2;

constexpr uint32_t kInputIdle = 0;
constexpr uint32_t kInputUp = 1;
constexpr uint32_t kInputDown = 2;
constexpr uint32_t kInputLeft = 3;
constexpr uint32_t kInputRight = 4;

}  // namespace mmo::msg
