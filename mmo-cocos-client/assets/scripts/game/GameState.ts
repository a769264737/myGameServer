import { INPUT_DELAY_FRAMES } from '../common/MsgIds';
import { BattleOrbPos, BattleState, MapObject, PlayerState } from './Types';

export type GameEvent =
    | { type: 'connected' }
    | { type: 'disconnected' }
    | { type: 'login_ok'; userId: number; isNew: boolean }
    | { type: 'login_fail'; reason: string }
    | { type: 'lobby'; onlineIds: number[]; players: PlayerState[]; mapObjects: MapObject[] }
    | { type: 'frame'; frameId: number; players: PlayerState[]; mapObjects: MapObject[] }
    | { type: 'set_name_ok'; name: string }
    | { type: 'set_name_fail'; reason: string }
    | { type: 'reset_ok' }
    | { type: 'reset_fail'; reason: string }
    | { type: 'battle_start'; battle: BattleState }
    | { type: 'battle_resolve'; msg: Record<string, unknown> }
    | { type: 'battle_end'; msg: Record<string, unknown> }
    | { type: 'battle_event'; text: string }
    | { type: 'log'; level: string; text: string };

type Listener = (ev: GameEvent) => void;

export class GameState {
    loggedIn = false;
    userId: number | null = null;
    playerName = '';
    frameId = 1;
    pendingMoveFrameId: number | null = null;
    myPredPos: { x: number; y: number } | null = null;

    playerStates: PlayerState[] = [];
    mapObjects: MapObject[] = [];

    inBattle = false;
    battleState: BattleState | null = null;
    battleDragPath: BattleOrbPos[] = [];
    battleSubmitting = false;
    battleEndPending = false;
    defeatedLocked = false;

    private listeners: Listener[] = [];

    on(listener: Listener) {
        this.listeners.push(listener);
    }

    off(listener: Listener) {
        this.listeners = this.listeners.filter((l) => l !== listener);
    }

    emit(ev: GameEvent) {
        for (let i = 0; i < this.listeners.length; i++) {
            this.listeners[i](ev);
        }
    }

    getMyState(): PlayerState | null {
        if (this.userId == null) return null;
        const base = this.playerStates.find((p) => p.user_id === this.userId) || null;
        if (this.myPredPos) {
            return {
                ...(base || {
                    user_id: this.userId,
                    x: this.myPredPos.x,
                    y: this.myPredPos.y,
                    floor: 1,
                    name: '',
                    hp: 0,
                    atk: 0,
                    def: 0,
                    level: 0,
                    exp: 0,
                    has_key: false,
                }),
                x: this.myPredPos.x,
                y: this.myPredPos.y,
            };
        }
        return base;
    }

    getPlayersForRender(): PlayerState[] {
        const my = this.getMyState();
        if (!my || this.userId == null || !this.myPredPos) {
            return this.playerStates.slice();
        }
        return this.playerStates.map((p) => {
            if (p.user_id !== this.userId) return p;
            return { ...p, x: my.x, y: my.y };
        });
    }

    resetPrediction() {
        const my = this.playerStates.find((p) => p.user_id === this.userId);
        this.myPredPos = my ? { x: my.x, y: my.y } : null;
    }

    applyLobby(msg: Record<string, unknown>) {
        this.playerStates = (msg.players as PlayerState[]) || [];
        this.mapObjects = (msg.map_objects as MapObject[]) || [];
        this.syncNameFromPlayers();
        this.resetPrediction();
        this.pendingMoveFrameId = null;
        this.emit({
            type: 'lobby',
            onlineIds: (msg.online_player_ids as number[]) || [],
            players: this.playerStates,
            mapObjects: this.mapObjects,
        });
    }

    applyFrame(msg: Record<string, unknown>) {
        const serverFrame = Number(msg.frame_id || 0);
        this.playerStates = (msg.players as PlayerState[]) || this.playerStates;
        this.mapObjects = (msg.map_objects as MapObject[]) || this.mapObjects;
        this.frameId = serverFrame + INPUT_DELAY_FRAMES;
        this.syncNameFromPlayers();
        this.resetPrediction();
        if (this.pendingMoveFrameId != null && serverFrame === this.pendingMoveFrameId) {
            this.pendingMoveFrameId = null;
        }
        this.emit({
            type: 'frame',
            frameId: serverFrame,
            players: this.playerStates,
            mapObjects: this.mapObjects,
        });
    }

    private syncNameFromPlayers() {
        if (this.userId == null) return;
        const me = this.playerStates.find((p) => p.user_id === this.userId);
        if (me && me.name && String(me.name).trim()) {
            this.playerName = String(me.name).trim();
        }
    }

    leaveBattle() {
        this.inBattle = false;
        this.battleState = null;
        this.battleDragPath = [];
        this.battleSubmitting = false;
        this.battleEndPending = false;
    }
}
