import { NATIVE } from 'cc/env';
import { GameConfig } from '../common/GameConfig';
import {
    UI,
    battleResolveFailedLog,
    decodeFailedLog,
    enterBattleLog,
    loginErrLog,
    loginOkLog,
    sendLoginLog,
    tcpConnectedLog,
} from '../common/UiStrings';
import { MsgId } from '../common/MsgIds';
import { protoBool, protoU64 } from '../common/ProtoUtil';
import { GameState } from '../game/GameState';
import { BattleState } from '../game/Types';
import { Proto } from '../proto/ProtoRegistry';
import { ITransport } from './ITransport';
import { NativeTcpTransport } from './NativeTcpTransport';
import { PacketCodec } from './PacketCodec';

type Plain = Record<string, unknown>;

function enc(type: { encode: (m: Plain) => { finish: () => Uint8Array }; create: (p: Plain) => Plain }, obj: Plain): Uint8Array {
    return type.encode(type.create(obj)).finish();
}

function dec<T extends Plain>(type: { decode: (b: Uint8Array) => T }, bytes: Uint8Array): T {
    return type.decode(bytes) as T;
}

export class GameClient {
    private transport: ITransport;
    private reconnectTimer: number | null = null;
    private loginWaitTimer: number | null = null;
    private manualClose = false;
    private wasConnected = false;

    constructor(
        private readonly config: GameConfig,
        private readonly state: GameState,
    ) {
        if (NativeTcpTransport.isAvailable()) {
            this.transport = new NativeTcpTransport();
        } else {
            this.transport = new NullTransport();
            if (!NATIVE) {
                this.state.emit({
                    type: 'log',
                    level: 'WARN',
                    text: UI.warnNoTcpPlugin,
                });
            }
        }
    }

    get connected(): boolean {
        return this.transport.isConnected();
    }

    get transportName(): string {
        return this.transport.name;
    }

    connect() {
        this.manualClose = false;
        if (!NativeTcpTransport.isAvailable()) {
            this.state.emit({
                type: 'log',
                level: 'ERR',
                text: `${UI.errNativeTcp} (transport=${this.transport.name})`,
            });
            return;
        }
        let ok = false;
        try {
            ok = this.transport.connect(this.config.serverHost, this.config.serverPort);
        } catch (e) {
            this.state.emit({
                type: 'log',
                level: 'ERR',
                text: `TCP connect exception: ${(e as Error).message}`,
            });
            return;
        }
        if (ok) {
            this.state.loggedIn = false;
            this.state.userId = null;
            this.state.emit({ type: 'connected' });
            this.state.emit({
                type: 'log',
                level: 'OK',
                text: tcpConnectedLog(this.config.serverHost, this.config.serverPort),
            });
            if (this.reconnectTimer != null) {
                clearTimeout(this.reconnectTimer);
                this.reconnectTimer = null;
            }
        } else {
            this.state.emit({ type: 'log', level: 'ERR', text: UI.tcpConnectFailed });
            this.scheduleReconnect();
        }
    }

    disconnect() {
        this.manualClose = true;
        if (this.reconnectTimer != null) {
            clearTimeout(this.reconnectTimer);
            this.reconnectTimer = null;
        }
        this.clearLoginWait();
        this.transport.disconnect();
    }

    tick() {
        const connected = this.transport.isConnected();
        if (this.wasConnected && !connected) {
            this.onDisconnected();
        }
        this.wasConnected = connected;
        if (!connected) {
            return;
        }
        const bodies = this.transport.poll();
        for (let i = 0; i < bodies.length; i++) {
            try {
                this.onEnvelopeBody(bodies[i]);
            } catch (e) {
                this.state.emit({
                    type: 'log',
                    level: 'ERR',
                    text: `packet handler: ${(e as Error).message}`,
                });
            }
        }
    }

    private onDisconnected() {
        this.state.loggedIn = false;
        this.state.userId = null;
        this.state.myPredPos = null;
        this.state.playerStates = [];
        this.state.mapObjects = [];
        this.state.leaveBattle();
        this.state.emit({ type: 'disconnected' });
        this.state.emit({ type: 'log', level: 'WARN', text: UI.connectionLost });
        if (!this.manualClose) {
            this.scheduleReconnect();
        }
    }

    private scheduleReconnect() {
        if (this.manualClose || this.reconnectTimer != null) {
            return;
        }
        this.reconnectTimer = setTimeout(() => {
            this.reconnectTimer = null;
            this.connect();
        }, 2000) as unknown as number;
    }

    private send(msgId: number, payload: Uint8Array) {
        if (!this.connected) {
            this.state.emit({ type: 'log', level: 'WARN', text: UI.notConnectedSend });
            return;
        }
        const packet = PacketCodec.encode(msgId, payload);
        if (!this.transport.send(packet)) {
            this.state.emit({ type: 'log', level: 'ERR', text: UI.sendFailed });
        }
    }

    login() {
        if (!this.connected) {
            this.state.emit({ type: 'log', level: 'WARN', text: UI.notConnectedSend });
            return;
        }
        const account = this.config.account.trim();
        const password = this.config.password;
        if (!account || !password) {
            this.state.emit({ type: 'log', level: 'WARN', text: UI.enterAccountPassword });
            return;
        }
        try {
            this.send(MsgId.LoginReq, enc(Proto.LoginReq, { account, password }));
            this.state.emit({ type: 'log', level: 'INFO', text: sendLoginLog(account) });
            this.startLoginWait();
        } catch (e) {
            this.state.emit({
                type: 'log',
                level: 'ERR',
                text: `login encode failed: ${(e as Error).message}`,
            });
        }
    }

    setName(name: string) {
        this.send(MsgId.SetNameReq, enc(Proto.SetNameReq, { name }));
    }

    resetPlayer() {
        this.send(MsgId.ResetPlayerReq, enc(Proto.ResetPlayerReq, {}));
    }

    sendMove(inputBits: number, frameId: number) {
        this.send(MsgId.FrameInputReq, enc(Proto.FrameInputReq, { frameId, inputBits }));
    }

    submitBattlePath(path: { x: number; y: number }[]) {
        this.send(
            MsgId.BattleMoveReq,
            enc(Proto.BattleMoveReq, {
                path: path.map((p) => ({ x: p.x, y: p.y })),
            }),
        );
    }

    private onEnvelopeBody(body: Uint8Array) {
        let env: Plain;
        try {
            env = PacketCodec.decodeEnvelope(body);
        } catch (e) {
            this.state.emit({ type: 'log', level: 'ERR', text: decodeFailedLog((e as Error).message) });
            return;
        }
        const msgId = Number(env.msgId ?? 0);
        const payload = (env.payload as Uint8Array) ?? new Uint8Array(0);

        switch (msgId) {
            case MsgId.LoginRsp:
                this.onLoginRsp(dec(Proto.LoginRsp, payload));
                break;
            case MsgId.LobbyStateNtf:
                this.onLobby(dec(Proto.LobbyStateNtf, payload));
                break;
            case MsgId.FrameUpdateNtf:
                this.onFrame(dec(Proto.FrameUpdateNtf, payload));
                break;
            case MsgId.SetNameRsp:
                this.onSetNameRsp(dec(Proto.SetNameRsp, payload));
                break;
            case MsgId.ResetPlayerRsp:
                this.onResetRsp(dec(Proto.ResetPlayerRsp, payload));
                break;
            case MsgId.BattleStartNtf:
                this.onBattleStart(dec(Proto.BattleStartNtf, payload));
                break;
            case MsgId.BattleResolveNtf:
                this.onBattleResolve(dec(Proto.BattleResolveNtf, payload));
                break;
            case MsgId.BattleEndNtf:
                this.onBattleEnd(dec(Proto.BattleEndNtf, payload));
                break;
            case MsgId.BattleEventNtf:
                this.onBattleEvent(dec(Proto.BattleEventNtf, payload));
                break;
            default:
                this.state.emit({
                    type: 'log',
                    level: 'WARN',
                    text: `unhandled msg_id=${msgId}`,
                });
                break;
        }
    }

    private startLoginWait() {
        if (this.loginWaitTimer != null) {
            clearTimeout(this.loginWaitTimer);
        }
        this.loginWaitTimer = setTimeout(() => {
            this.loginWaitTimer = null;
            if (!this.state.loggedIn && this.connected) {
                this.state.emit({ type: 'log', level: 'ERR', text: UI.loginNoResponse });
            }
        }, 5000) as unknown as number;
    }

    private clearLoginWait() {
        if (this.loginWaitTimer != null) {
            clearTimeout(this.loginWaitTimer);
            this.loginWaitTimer = null;
        }
    }

    private onLoginRsp(msg: Plain) {
        this.clearLoginWait();
        if (protoBool(msg.ok)) {
            this.state.loggedIn = true;
            this.state.userId = protoU64(msg.userId);
            this.state.playerName = '';
            this.state.resetPrediction();
            this.state.pendingMoveFrameId = null;
            this.config.saveLogin(this.config.account.trim(), this.config.password);
            this.state.emit({
                type: 'login_ok',
                userId: this.state.userId,
                isNew: Boolean(msg.isNewUser),
            });
            this.state.emit({
                type: 'log',
                level: 'OK',
                text: loginOkLog(this.state.userId),
            });
        } else {
            this.state.loggedIn = false;
            this.state.userId = null;
            this.state.myPredPos = null;
            this.state.emit({ type: 'login_fail', reason: String(msg.reason || 'unknown') });
            this.state.emit({ type: 'log', level: 'ERR', text: loginErrLog(msg.reason) });
        }
    }

    private onLobby(msg: Plain) {
        this.state.applyLobby(this.lobbyToRecord(msg));
    }

    private onFrame(msg: Plain) {
        this.state.applyFrame(this.frameToRecord(msg));
    }

    private onSetNameRsp(msg: Plain) {
        if (msg.ok) {
            this.state.playerName = String(msg.name || '');
            this.state.emit({ type: 'set_name_ok', name: this.state.playerName });
        } else {
            this.state.emit({ type: 'set_name_fail', reason: String(msg.reason || '') });
        }
    }

    private onResetRsp(msg: Plain) {
        if (msg.ok) {
            this.state.emit({ type: 'reset_ok' });
        } else {
            this.state.emit({ type: 'reset_fail', reason: String(msg.reason || '') });
        }
    }

    private onBattleStart(msg: Plain) {
        this.state.inBattle = true;
        const battle: BattleState = {
            floor: Number(msg.floor ?? 1),
            monster_x: Number(msg.monsterX ?? 0),
            monster_y: Number(msg.monsterY ?? 0),
            monster_name: String(msg.monsterName || 'monster'),
            monster_hp: Number(msg.monsterHp ?? 0),
            monster_atk: Number(msg.monsterAtk ?? 0),
            monster_def: Number(msg.monsterDef ?? 0),
            monster_level: Number(msg.monsterLevel ?? 0),
            monster_exp: Number(msg.monsterExp ?? 0),
            player_hp: Number(msg.playerHp ?? 0),
            player_atk: Number(msg.playerAtk ?? 0),
            player_def: Number(msg.playerDef ?? 0),
            board_width: Number(msg.boardWidth || 6),
            board_height: Number(msg.boardHeight || 5),
            board_orbs: ((msg.boardOrbs as number[]) || []).map((v) => Number(v)),
            move_time_limit_ms: Number(msg.moveTimeLimitMs || 6000),
            monster_hp_max: Number(msg.monsterHp ?? 0),
            player_hp_max: Number(msg.playerHp ?? 0),
            deadline_ms: 0,
        };
        this.state.battleState = battle;
        this.state.battleDragPath = [];
        this.state.emit({ type: 'battle_start', battle });
        this.state.emit({ type: 'log', level: 'OK', text: enterBattleLog(battle.monster_name) });
    }

    private onBattleResolve(msg: Plain) {
        this.state.battleSubmitting = false;
        if (!this.state.inBattle || !this.state.battleState) {
            return;
        }
        if (!msg.ok) {
            this.state.emit({ type: 'log', level: 'ERR', text: battleResolveFailedLog(msg.reason) });
            return;
        }
        const b = this.state.battleState;
        b.monster_hp = Number(msg.monsterHp ?? 0);
        b.player_hp = Number(msg.playerHp ?? 0);
        b.board_orbs = ((msg.boardOrbs as number[]) || b.board_orbs).map((v) => Number(v));
        b.deadline_ms = 0;
        this.state.emit({ type: 'battle_resolve', msg });
    }

    private onBattleEnd(msg: Plain) {
        this.state.battleEndPending = true;
        if (!msg.victory) {
            this.state.defeatedLocked = true;
        }
        this.state.emit({ type: 'battle_end', msg });
    }

    private onBattleEvent(msg: Plain) {
        let line = String(msg.text || '');
        if (!line) {
            const attacker = String(msg.attacker || UI.battlePlayer);
            const target = String(msg.target || UI.battleTarget);
            const t = Number(msg.eventType ?? 0);
            if (t === 1) {
                line = `${attacker}${UI.battleAttack}${target}${UI.battleDamage}${msg.damage ?? 0}`;
            } else if (t === 2) {
                line = `${attacker}${UI.battleKilled}${target}`;
            } else if (t === 3) {
                line = `${attacker}${UI.battleDefeatedBy}${target}${UI.battleDefeatEnd}`;
            }
        }
        this.state.emit({ type: 'battle_event', text: line });
    }

    private lobbyToRecord(msg: Plain): Record<string, unknown> {
        return {
            online_player_ids: ((msg.onlinePlayerIds as number[]) || []).map(Number),
            players: ((msg.players as Plain[]) || []).map((p) => this.playerToRecord(p)),
            map_objects: ((msg.mapObjects as Plain[]) || []).map((m) => this.mapObjToRecord(m)),
        };
    }

    private frameToRecord(msg: Plain): Record<string, unknown> {
        return {
            frame_id: msg.frameId,
            players: ((msg.players as Plain[]) || []).map((p) => this.playerToRecord(p)),
            map_objects: ((msg.mapObjects as Plain[]) || []).map((m) => this.mapObjToRecord(m)),
        };
    }

    private playerToRecord(p: Plain): Record<string, unknown> {
        return {
            user_id: protoU64(p.userId),
            x: p.x,
            y: p.y,
            floor: p.floor,
            name: p.name,
            hp: p.hp,
            atk: p.atk,
            def: p.def,
            level: p.level,
            exp: Number(p.exp),
            has_key: p.hasKey,
        };
    }

    private mapObjToRecord(m: Plain): Record<string, unknown> {
        return {
            x: m.x,
            y: m.y,
            floor: m.floor,
            type: m.type,
            monster_name: m.monsterName,
            monster_hp: m.monsterHp,
            monster_atk: m.monsterAtk,
            monster_def: m.monsterDef,
            monster_level: m.monsterLevel,
            monster_exp: Number(m.monsterExp),
        };
    }
}

class NullTransport implements ITransport {
    readonly name = 'none';
    connect(): boolean {
        return false;
    }
    disconnect(): void {}
    isConnected(): boolean {
        return false;
    }
    send(): boolean {
        return false;
    }
    poll(): Uint8Array[] {
        return [];
    }
}
