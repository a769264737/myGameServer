import { resources, SpriteFrame, Texture2D } from 'cc';

/** Server board_orbs id: 1-5 match colors, 6 = heal (pink). */
export const BATTLE_ORB_MAX = 6;

const ORB_RESOURCE_PATHS: Record<number, string> = {
    1: 'battle/orbs/orb_1',
    2: 'battle/orbs/orb_2',
    3: 'battle/orbs/orb_3',
    4: 'battle/orbs/orb_4',
    5: 'battle/orbs/orb_5',
    6: 'battle/orbs/orb_6',
};

const frames: (SpriteFrame | null)[] = [];

function applyPixelFilter(sf: SpriteFrame) {
    const tex = sf.texture;
    if (tex) {
        tex.setFilters(Texture2D.Filter.NEAREST, Texture2D.Filter.NEAREST);
    }
    sf.packable = false;
}

/** Map legacy server id 7 (old heal) to pink orb 6. */
export function mapServerOrbId(serverId: number): number {
    if (serverId <= 0) {
        return 0;
    }
    if (serverId === 7) {
        return 6;
    }
    if (serverId > BATTLE_ORB_MAX) {
        return 0;
    }
    return serverId;
}

function parseOrbIdFromAsset(name: string): number {
    const m = /orb[_-]?(\d+)/i.exec(name);
    if (!m) {
        return 0;
    }
    const id = parseInt(m[1], 10);
    return id >= 1 && id <= BATTLE_ORB_MAX ? id : 0;
}

function storeFrame(id: number, sf: SpriteFrame | null) {
    if (id >= 1 && id <= BATTLE_ORB_MAX && sf) {
        applyPixelFilter(sf);
        frames[id] = sf;
    }
}

function loadOneOrb(id: number, done: () => void) {
    const path = ORB_RESOURCE_PATHS[id];
    resources.load(`${path}/spriteFrame`, SpriteFrame, (err, sf) => {
        if (!err && sf) {
            storeFrame(id, sf);
            done();
            return;
        }
        resources.load(path, SpriteFrame, (err2, sf2) => {
            if (!err2 && sf2) {
                storeFrame(id, sf2);
            } else {
                console.warn(`[BattleOrbAssets] load failed: ${path}`, err || err2);
            }
            done();
        });
    });
}

export function preloadBattleOrbs(done?: (ok: boolean) => void) {
    const ids = [1, 2, 3, 4, 5, 6];
    let pending = ids.length + 1;

    const finishOne = () => {
        pending -= 1;
        if (pending === 0) {
            done?.(battleOrbsReady());
        }
    };

    for (let i = 0; i < ids.length; i++) {
        loadOneOrb(ids[i], finishOne);
    }

    resources.loadDir('battle/orbs', SpriteFrame, (err, assets) => {
        if (!err && assets) {
            for (let i = 0; i < assets.length; i++) {
                const sf = assets[i];
                const id = parseOrbIdFromAsset(sf.name || '');
                storeFrame(id, sf);
            }
        }
        finishOne();
    });
}

export function getOrbSpriteFrame(serverId: number): SpriteFrame | null {
    const id = mapServerOrbId(serverId);
    if (id <= 0) {
        return null;
    }
    return frames[id] ?? null;
}

export function battleOrbsReady(): boolean {
    for (let id = 1; id <= BATTLE_ORB_MAX; id++) {
        if (frames[id]) {
            return true;
        }
    }
    return false;
}
