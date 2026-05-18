/**
 * Protobuf types for mmo.net - explicit imports (side-effect-only imports are stripped in native build).
 */
import pbGlobalBundle from './lib/pb-global.js';
import pbJsBundle from './lib/pb.js';
import descriptor from './messages.json';

type PbRuntime = {
    Root: { fromJSON: (json: object) => { lookupType: (name: string) => PbType } };
};

type PbType = {
    create: (obj: object) => object;
    encode: (msg: object) => { finish: () => Uint8Array };
    decode: (bytes: Uint8Array) => object;
};

function resolvePbModule(mod: unknown): PbRuntime | null {
    if (!mod || typeof mod !== 'object') {
        return null;
    }
    const direct = mod as PbRuntime & { default?: PbRuntime };
    if (direct.Root?.fromJSON) {
        return direct;
    }
    if (direct.default?.Root?.fromJSON) {
        return direct.default;
    }
    return null;
}

function bootstrapProtobuf(): PbRuntime {
    const g = globalThis as typeof globalThis & { __MMO_PB__?: PbRuntime; protobuf?: PbRuntime };
    if (g.__MMO_PB__?.Root?.fromJSON) {
        return g.__MMO_PB__;
    }

    const fromGlobal = resolvePbModule(pbGlobalBundle);
    if (fromGlobal) {
        g.__MMO_PB__ = fromGlobal;
        return fromGlobal;
    }

    const fromJs = resolvePbModule(pbJsBundle);
    if (fromJs) {
        g.__MMO_PB__ = fromJs;
        return fromJs;
    }

    if (g.protobuf?.Root?.fromJSON) {
        g.__MMO_PB__ = g.protobuf;
        return g.protobuf;
    }

    throw new Error(
        'protobuf failed to load. Run: .\\tools\\gen_proto.ps1 then delete library and temp, rebuild Windows player.',
    );
}

let rootInstance: ReturnType<PbRuntime['Root']['fromJSON']> | null = null;

function getRoot() {
    if (!rootInstance) {
        rootInstance = bootstrapProtobuf().Root.fromJSON(descriptor as object);
    }
    return rootInstance;
}

function lookup(name: string): PbType {
    const t = getRoot().lookupType(name);
    if (!t) {
        throw new Error(`protobuf type not found: ${name}`);
    }
    return t as PbType;
}

const typeNames = {
    Envelope: 'mmo.net.Envelope',
    HeartbeatReq: 'mmo.net.HeartbeatReq',
    HeartbeatRsp: 'mmo.net.HeartbeatRsp',
    FrameInputReq: 'mmo.net.FrameInputReq',
    FrameUpdateNtf: 'mmo.net.FrameUpdateNtf',
    LoginReq: 'mmo.net.LoginReq',
    LoginRsp: 'mmo.net.LoginRsp',
    LobbyStateNtf: 'mmo.net.LobbyStateNtf',
    SetNameReq: 'mmo.net.SetNameReq',
    SetNameRsp: 'mmo.net.SetNameRsp',
    ResetPlayerReq: 'mmo.net.ResetPlayerReq',
    ResetPlayerRsp: 'mmo.net.ResetPlayerRsp',
    BattleMoveReq: 'mmo.net.BattleMoveReq',
    BattleStartNtf: 'mmo.net.BattleStartNtf',
    BattleResolveNtf: 'mmo.net.BattleResolveNtf',
    BattleEndNtf: 'mmo.net.BattleEndNtf',
    BattleEventNtf: 'mmo.net.BattleEventNtf',
    BattleOrbPos: 'mmo.net.BattleOrbPos',
    PlayerGridState: 'mmo.net.PlayerGridState',
    MapObjectState: 'mmo.net.MapObjectState',
} as const;

const cache: Partial<Record<keyof typeof typeNames, PbType>> = {};

/** All mmo.net message types used by the client. */
export const Proto: { [K in keyof typeof typeNames]: PbType } = new Proxy(
    {} as { [K in keyof typeof typeNames]: PbType },
    {
        get(_target, prop: string) {
            const key = prop as keyof typeof typeNames;
            if (!(key in typeNames)) {
                return undefined;
            }
            if (!cache[key]) {
                cache[key] = lookup(typeNames[key]);
            }
            return cache[key];
        },
    },
);

/** Warm up at load (fail fast in log if mis-built). */
try {
    bootstrapProtobuf();
    getRoot();
    console.log('[ProtoRegistry] protobuf ready');
} catch (e) {
    console.error('[ProtoRegistry] bootstrap failed:', (e as Error).message);
}
