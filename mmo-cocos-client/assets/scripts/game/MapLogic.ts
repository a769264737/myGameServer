import { MAP_SIZE } from '../common/MsgIds';
import { MapObject, PlayerState } from './Types';

export class MapLogic {
    static getMapObjAt(mapObjects: MapObject[], x: number, y: number, floor: number): MapObject | null {
        for (let i = 0; i < mapObjects.length; i++) {
            const m = mapObjects[i];
            const f = Number.isFinite(m.floor) ? m.floor : 1;
            if (f === floor && m.x === x && m.y === y) {
                return m;
            }
        }
        return null;
    }

    static isCellBlockedByMap(mapObjects: MapObject[], x: number, y: number, floor: number, hasKey: boolean): boolean {
        const obj = MapLogic.getMapObjAt(mapObjects, x, y, floor);
        if (!obj) return false;
        if (obj.type === 'wall') return true;
        if (obj.type === 'door_locked') return !hasKey;
        if (obj.type === 'monster') return false;
        if (obj.type === 'chest') return true;
        return false;
    }

    static canWalk(
        players: PlayerState[],
        mapObjects: MapObject[],
        x: number,
        y: number,
        floor: number,
        hasKey: boolean,
    ): boolean {
        if (x < 0 || x >= MAP_SIZE || y < 0 || y >= MAP_SIZE) {
            return false;
        }
        return !MapLogic.isCellBlockedByMap(mapObjects, x, y, floor, hasKey);
    }

    static nextPos(x: number, y: number, inputBits: number): { x: number; y: number } {
        let nx = x;
        let ny = y;
        if (inputBits === 1) ny -= 1;
        else if (inputBits === 2) ny += 1;
        else if (inputBits === 3) nx -= 1;
        else if (inputBits === 4) nx += 1;
        return { x: nx, y: ny };
    }
}
