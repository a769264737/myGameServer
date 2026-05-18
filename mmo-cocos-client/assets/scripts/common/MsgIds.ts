export const MsgId = {
    HeartbeatReq: 1,
    HeartbeatRsp: 2,
    FrameInputReq: 3,
    FrameUpdateNtf: 4,
    LoginReq: 10,
    LoginRsp: 11,
    LobbyStateNtf: 12,
    SetNameReq: 13,
    SetNameRsp: 14,
    ResetPlayerReq: 15,
    ResetPlayerRsp: 16,
    BattleMoveReq: 17,
    BattleStartNtf: 18,
    BattleResolveNtf: 19,
    BattleEndNtf: 20,
    BattleEventNtf: 21,
} as const;

export const InputBits = {
    Idle: 0,
    Up: 1,
    Down: 2,
    Left: 3,
    Right: 4,
} as const;

export const MAP_SIZE = 10;
export const INPUT_DELAY_FRAMES = 2;
export const DEFAULT_SERVER_HOST = '127.0.0.1';
export const DEFAULT_SERVER_PORT = 5000;
