import {
    _decorator,
    Button,
    Color,
    Component,
    EditBox,
    EventTouch,
    Graphics,
    Label,
    Mask,
    Node,
    Sprite,
    tween,
    UITransform,
    Vec3,
    Widget,
} from 'cc';
import { GameConfig } from './common/GameConfig';
import {
    UI,
    battleDefeatText,
    battleInfoText,
    battleVictoryText,
    cannotMoveLog,
    loggedInStatus,
    loginFailedStatus,
    moveLog,
    setNameOkLog,
    waitConfirmLog,
} from './common/UiStrings';
import { GameLog } from './common/GameLog';
import { applyEditBoxFont, applyUiFont } from './common/UiText';
import { InputBits, MAP_SIZE } from './common/MsgIds';
import { GameEvent, GameState } from './game/GameState';
import { MapLogic } from './game/MapLogic';
import { BattleOrbPos, BattleState, PlayerState } from './game/Types';
import { battleOrbsReady, getOrbSpriteFrame, preloadBattleOrbs } from './game/BattleOrbAssets';
import { GameClient } from './net/GameClient';

const { ccclass, property } = _decorator;

const TILE = 44;
const GAP = 4;
const BATTLE_CELL = 46;
const BATTLE_GAP = 6;
/** Slightly smaller than cell so PNG fringe / gap pixels are not stretched to edges. */
const BATTLE_ORB_DISPLAY = 42;

type BattleLayout = {
    w: number;
    h: number;
    cell: number;
    gap: number;
    step: number;
    totalW: number;
    totalH: number;
};
const LOG_FONT_SIZE = 11;
const LOG_LINE_HEIGHT = 14;
const LOG_PATH_FONT_SIZE = 10;
const PANEL_BG = new Color(15, 23, 42, 255);

@ccclass('GameApp')
export class GameApp extends Component {
    @property(Label)
    statusLabel: Label | null = null;

    private config = new GameConfig();
    private state = new GameState();
    private client = new GameClient(this.config, this.state);

    private root!: Node;
    private loginPanel!: Node;
    private hallPanel!: Node;
    private battlePanel!: Node;

    private hostEdit!: EditBox;
    private portEdit!: EditBox;
    private accountEdit!: EditBox;
    private passwordEdit!: EditBox;
    private nameEdit!: EditBox;
    private logEdit!: EditBox;
    private logPathLabel!: Label;

    private mapGraphics!: Graphics;
    private playerListLabel!: Label;
    private battleBoardNode!: Node;
    private battleOrbLayer!: Node;
    private battleOrbSlots: { node: Node; sprite: Sprite }[] = [];
    private battleOrbGfx!: Graphics;
    private battleDragFloater!: Node;
    private battleDragFloaterSprite!: Sprite;
    private battleInfoLabel!: Label;
    private battleEndLabel!: Label;
    private battleEndBox!: Node;

    private battleTimer: number | null = null;
    private battleDragging = false;
    private battleHoverCell: BattleOrbPos | null = null;
    private battleLastSubmitBoard: number[] | null = null;
    private battleBoardRenderOverride: number[] | null = null;
    private battleExplodeSet: Set<number> | null = null;
    private battleFallSet: Set<number> | null = null;
    private battleResolveAnimGen = 0;
    private onGameEvent = (ev: GameEvent) => this.handleEvent(ev);

    onLoad() {
        this.config.loadFromStorage();
        this.buildUi();
        this.state.on(this.onGameEvent);
        this.refreshUi();
    }

    onDestroy() {
        this.state.off(this.onGameEvent);
        this.client.disconnect();
        if (this.battleTimer != null) {
            clearInterval(this.battleTimer);
        }
    }

    private buildUi() {
        const canvas = this.node;
        this.root = canvas;

        this.loginPanel = this.createPanel('LoginPanel');
        this.hallPanel = this.createPanel('HallPanel');
        this.battlePanel = this.createPanel('BattlePanel');
        this.battlePanel.active = false;

        this.buildLoginPanel();
        this.buildHallPanel();
        this.buildBattlePanel();
        this.buildSharedLog(canvas);
        this.scheduleOnce(() => this.refreshAllFonts(), 0);

        const statusNode = new Node('Status');
        statusNode.parent = canvas;
        const st = statusNode.addComponent(UITransform);
        st.setContentSize(800, 32);
        const w = statusNode.addComponent(Widget);
        w.isAlignTop = true;
        w.isAlignLeft = true;
        w.isAlignRight = true;
        w.top = 6;
        w.left = w.right = 12;
        w.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;
        this.statusLabel = statusNode.addComponent(Label);
        this.statusLabel.fontSize = 18;
        this.statusLabel.color = new Color(200, 220, 255);
        applyUiFont(this.statusLabel);
        this.statusLabel.string = `${UI.statusGame} | ${this.config.getPlatformHint()}`;
        const logPath = GameLog.getFilePath();
        if (logPath) {
            GameLog.append(`log file: ${logPath}`);
        }
    }

    /** Log on Canvas (bottom-left): EditBox for select + Ctrl+C on Windows. */
    private buildSharedLog(canvas: Node) {
        const logWrap = new Node('LogWrap');
        logWrap.parent = canvas;
        logWrap.addComponent(UITransform).setContentSize(520, 76);
        const w = logWrap.addComponent(Widget);
        w.isAlignBottom = true;
        w.isAlignLeft = true;
        w.bottom = 6;
        w.left = 8;
        w.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;

        this.logPathLabel = this.addLabel(logWrap, '', 0, 30, LOG_PATH_FONT_SIZE, new Color(120, 140, 160)).getComponent(
            Label,
        )!;
        const pathUi = this.logPathLabel.node.getComponent(UITransform)!;
        pathUi.setContentSize(500, 16);
        this.logPathLabel.overflow = Label.Overflow.CLAMP;

        const logNode = new Node('Log');
        logNode.parent = logWrap;
        logNode.setPosition(0, -14, 0);
        logNode.addComponent(UITransform).setContentSize(500, 52);
        this.logEdit = logNode.addComponent(EditBox);
        this.logEdit.readOnly = true;
        this.logEdit.fontSize = LOG_FONT_SIZE;
        this.logEdit.lineHeight = LOG_LINE_HEIGHT;
        this.logEdit.maxLength = 8000;
        this.logEdit.string = '';
        applyEditBoxFont(this.logEdit);
        this.applyLogFontSizes();
        this.updateLogPathHint();
    }

    private applyLogFontSizes() {
        if (!this.logEdit) {
            return;
        }
        this.logEdit.fontSize = LOG_FONT_SIZE;
        this.logEdit.lineHeight = LOG_LINE_HEIGHT;
        if (this.logEdit.textLabel) {
            this.logEdit.textLabel.fontSize = LOG_FONT_SIZE;
            this.logEdit.textLabel.lineHeight = LOG_LINE_HEIGHT;
        }
        if (this.logEdit.placeholderLabel) {
            this.logEdit.placeholderLabel.fontSize = LOG_FONT_SIZE;
        }
    }

    private updateLogPathHint() {
        if (!this.logPathLabel) {
            return;
        }
        const path = GameLog.getPreferredPath();
        this.logPathLabel.string = path ? `${UI.logFileHint}${path}` : '';
    }

    update() {
        this.client.tick();
    }

    private refreshAllFonts() {
        applyEditBoxFont(this.hostEdit);
        applyEditBoxFont(this.portEdit);
        applyEditBoxFont(this.accountEdit);
        applyEditBoxFont(this.passwordEdit);
        applyEditBoxFont(this.nameEdit);
        applyUiFont(this.statusLabel);
        applyEditBoxFont(this.logEdit);
        this.applyLogFontSizes();
        applyUiFont(this.playerListLabel);
        applyUiFont(this.battleInfoLabel);
        applyUiFont(this.battleEndLabel);
    }

    private stretchToParent(
        node: Node,
        top = 0,
        bottom = 0,
        left = 0,
        right = 0,
    ) {
        const w = node.addComponent(Widget);
        w.isAlignTop = w.isAlignBottom = w.isAlignLeft = w.isAlignRight = true;
        w.top = top;
        w.bottom = bottom;
        w.left = left;
        w.right = right;
        w.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;
    }

    private addPanelBackground(panel: Node, fill: Color) {
        const bg = new Node('PanelBg');
        bg.parent = panel;
        bg.setSiblingIndex(0);
        bg.addComponent(UITransform);
        this.stretchToParent(bg);
        const g = bg.addComponent(Graphics);
        const redraw = () => {
            const sz = bg.getComponent(UITransform)!.contentSize;
            if (sz.width < 1 || sz.height < 1) {
                return;
            }
            g.clear();
            g.fillColor = fill;
            g.rect(-sz.width / 2, -sz.height / 2, sz.width, sz.height);
            g.fill();
        };
        bg.on(Node.EventType.SIZE_CHANGED, redraw);
        this.scheduleOnce(redraw, 0);
    }

    private createPanel(name: string): Node {
        const n = new Node(name);
        n.parent = this.root;
        n.addComponent(UITransform);
        this.stretchToParent(n);
        this.addPanelBackground(n, PANEL_BG);
        return n;
    }

    private buildLoginPanel() {
        const form = new Node('LoginForm');
        form.parent = this.loginPanel;
        form.addComponent(UITransform).setContentSize(420, 420);
        const fw = form.addComponent(Widget);
        fw.isAlignVerticalCenter = true;
        fw.isAlignHorizontalCenter = true;
        fw.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;

        let y = 160;
        this.hostEdit = this.addEdit(form, '127.0.0.1', y, 320);
        this.hostEdit.string = this.config.serverHost;
        this.portEdit = this.addEdit(form, '5000', y, 120);
        this.portEdit.node.setPosition(220, y, 0);
        this.portEdit.string = String(this.config.serverPort);
        y -= 56;
        this.accountEdit = this.addEdit(form, UI.accountPh, y, 320);
        this.accountEdit.string = this.config.account;
        y -= 56;
        this.passwordEdit = this.addEdit(form, UI.passwordPh, y, 320);
        this.passwordEdit.inputFlag = EditBox.InputFlag.PASSWORD;
        this.passwordEdit.string = this.config.password;
        y -= 70;
        this.addButton(form, UI.connect, -180, y, () => this.onConnectClick());
        this.addButton(form, UI.login, 0, y, () => this.onLoginClick());
        this.addButton(form, UI.disconnect, 120, y, () => this.client.disconnect());
        this.addButton(form, UI.copyLog, 200, y, () => this.onCopyLogClick());
        this.addButton(form, UI.openLog, 320, y, () => this.onOpenLogClick());
        y -= 56;
        this.addLabel(form, UI.loginHint, 0, y, 16, new Color(148, 163, 184));
    }

    private buildHallPanel() {
        const body = new Node('HallBody');
        body.parent = this.hallPanel;
        body.addComponent(UITransform);
        this.stretchToParent(body, 44, 84, 12, 12);

        const mapNode = new Node('Map');
        mapNode.parent = body;
        const mapUi = mapNode.addComponent(UITransform);
        mapUi.setContentSize(MAP_SIZE * (TILE + GAP), MAP_SIZE * (TILE + GAP));
        const mapW = mapNode.addComponent(Widget);
        mapW.isAlignLeft = true;
        mapW.isAlignVerticalCenter = true;
        mapW.left = 16;
        mapW.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;
        this.mapGraphics = mapNode.addComponent(Graphics);

        const right = new Node('Right');
        right.parent = body;
        const rui = right.addComponent(UITransform);
        rui.setContentSize(380, 400);
        const rw = right.addComponent(Widget);
        rw.isAlignTop = rw.isAlignBottom = rw.isAlignRight = true;
        rw.top = 0;
        rw.bottom = 0;
        rw.right = 16;
        rw.left = 520;
        rw.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;

        this.nameEdit = this.addEdit(right, UI.roleNamePh, 160, 280, 280);
        this.addButton(right, UI.setName, 0, 220, () => {
            const name = this.nameEdit.string.trim();
            if (name) this.client.setName(name);
        });
        this.addButton(right, UI.resetRole, 0, 160, () => this.client.resetPlayer());

        this.playerListLabel = this.addLabel(right, UI.onlinePlayers, 0, 80, 16, new Color(226, 232, 240)).getComponent(Label)!;
        this.playerListLabel.overflow = Label.Overflow.RESIZE_HEIGHT;
        const plUi = this.playerListLabel.node.getComponent(UITransform)!;
        plUi.setContentSize(360, 200);

        const dirs = [
            { name: UI.up, bits: InputBits.Up, x: 0, y: -120 },
            { name: UI.down, bits: InputBits.Down, x: 0, y: -200 },
            { name: UI.left, bits: InputBits.Left, x: -80, y: -160 },
            { name: UI.right, bits: InputBits.Right, x: 80, y: -160 },
        ];
        for (const d of dirs) {
            this.addButton(right, d.name, d.x, d.y, () => this.tryMove(d.bits, d.name));
        }
    }

    private onConnectClick() {
        try {
            this.config.serverHost = this.readEditValue(this.hostEdit, this.config.serverHost);
            const p = parseInt(this.readEditValue(this.portEdit, String(this.config.serverPort)), 10);
            this.config.serverPort = Number.isNaN(p) ? 5000 : p;
            GameLog.append(`[INFO] connect ${this.config.serverHost}:${this.config.serverPort}`);
            this.setStatus(UI.connecting);
            this.client.connect();
        } catch (e) {
            const msg = (e as Error).message || String(e);
            GameLog.append(`[ERR] connect exception: ${msg}`);
            this.setStatus(msg);
        }
    }

    private onCopyLogClick() {
        GameLog.writeAllFiles();
        const path = GameLog.getPreferredPath();
        if (GameLog.copyToClipboard()) {
            this.appendLog(`[OK] ${UI.logCopied}`);
            this.setStatus(UI.logCopied);
            return;
        }
        if (GameLog.openInEditor()) {
            this.appendLog(`[OK] ${UI.logOpenedNotepad}`);
            this.setStatus(UI.logOpenedNotepad);
            return;
        }
        if (path) {
            this.appendLog(`[INFO] ${UI.logCopyHintFile}`);
            this.setStatus(path);
        } else {
            this.appendLog('[WARN] Ctrl+A in log box, then Ctrl+C');
        }
    }

    private onOpenLogClick() {
        GameLog.writeAllFiles();
        const path = GameLog.getPreferredPath();
        if (GameLog.openInEditor()) {
            this.appendLog(`[OK] ${UI.logOpenedNotepad}`);
            this.setStatus(UI.logOpenedNotepad);
            return;
        }
        if (path) {
            this.appendLog(`[INFO] open manually: ${path}`);
            this.setStatus(path);
        }
    }

    private readEditValue(edit: EditBox, fallback = ''): string {
        const text = edit.string?.trim() ?? '';
        return text || fallback;
    }

    private onLoginClick() {
        this.config.serverHost = this.readEditValue(this.hostEdit, this.config.serverHost);
        const p = parseInt(this.readEditValue(this.portEdit, String(this.config.serverPort)), 10);
        this.config.serverPort = Number.isNaN(p) ? 5000 : p;
        this.config.account = this.readEditValue(this.accountEdit, this.config.account);
        const pwd = this.passwordEdit.string?.trim();
        this.config.password = pwd || this.config.password || '123456';

        const doLogin = () => this.client.login();

        if (!this.client.connected) {
            this.appendLog(`[INFO] ${UI.connecting}`);
            this.setStatus(UI.connecting);
            this.client.connect();
            if (this.client.connected) {
                doLogin();
            } else {
                this.scheduleOnce(() => {
                    if (this.client.connected) {
                        doLogin();
                    }
                }, 0.15);
            }
            return;
        }
        doLogin();
    }

    private buildBattlePanel() {
        const body = new Node('BattleBody');
        body.parent = this.battlePanel;
        body.addComponent(UITransform);
        this.stretchToParent(body, 44, 84, 12, 12);

        const info = new Node('BattleInfo');
        info.parent = body;
        const infoW = info.addComponent(Widget);
        infoW.isAlignTop = true;
        infoW.isAlignHorizontalCenter = true;
        infoW.top = 8;
        infoW.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;
        this.battleInfoLabel = info.addComponent(Label);
        this.battleInfoLabel.fontSize = 18;
        this.battleInfoLabel.color = new Color(226, 232, 240);
        applyUiFont(this.battleInfoLabel);

        const board = new Node('BattleBoard');
        board.parent = body;
        this.battleBoardNode = board;
        const boardUi = board.addComponent(UITransform);
        boardUi.setContentSize(360, 320);
        boardUi.setAnchorPoint(0.5, 0.5);
        const boardW = board.addComponent(Widget);
        boardW.isAlignHorizontalCenter = true;
        boardW.isAlignVerticalCenter = true;
        boardW.bottom = 48;
        boardW.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;

        const orbGfxNode = new Node('OrbGfx');
        orbGfxNode.parent = board;
        this.battleOrbGfx = orbGfxNode.addComponent(Graphics);

        this.battleOrbLayer = new Node('OrbLayer');
        this.battleOrbLayer.parent = board;

        this.battleDragFloater = new Node('DragFloater');
        this.battleDragFloater.parent = board;
        this.battleDragFloater.active = false;
        const floaterUi = this.battleDragFloater.addComponent(UITransform);
        floaterUi.setContentSize(BATTLE_ORB_DISPLAY, BATTLE_ORB_DISPLAY);
        floaterUi.setAnchorPoint(0.5, 0.5);
        const floaterMask = this.battleDragFloater.addComponent(Mask);
        floaterMask.type = Mask.Type.GRAPHICS_ELLIPSE;
        const floaterSpriteNode = new Node('Sprite');
        floaterSpriteNode.parent = this.battleDragFloater;
        const floaterSpUi = floaterSpriteNode.addComponent(UITransform);
        floaterSpUi.setContentSize(BATTLE_ORB_DISPLAY, BATTLE_ORB_DISPLAY);
        floaterSpUi.setAnchorPoint(0.5, 0.5);
        this.battleDragFloaterSprite = floaterSpriteNode.addComponent(Sprite);
        this.battleDragFloaterSprite.sizeMode = Sprite.SizeMode.CUSTOM;

        board.on(Node.EventType.TOUCH_START, (ev: EventTouch) => this.onBattleTouch(ev, true), this);
        board.on(Node.EventType.TOUCH_MOVE, (ev: EventTouch) => this.onBattleTouch(ev, false), this);
        board.on(Node.EventType.TOUCH_END, () => this.onBattleTouchEnd(), this);
        board.on(Node.EventType.TOUCH_CANCEL, () => this.onBattleTouchEnd(), this);

        this.addButton(body, UI.submitPath, 0, 0, () => this.submitBattle());
        const submitBtn = body.getChildByName(`Btn_${UI.submitPath}`);
        if (submitBtn) {
            const sw = submitBtn.addComponent(Widget);
            sw.isAlignBottom = true;
            sw.isAlignHorizontalCenter = true;
            sw.bottom = 12;
            sw.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;
        }

        this.battleEndBox = new Node('BattleEnd');
        this.battleEndBox.parent = body;
        this.battleEndBox.active = false;
        const endW = this.battleEndBox.addComponent(Widget);
        endW.isAlignHorizontalCenter = true;
        endW.isAlignVerticalCenter = true;
        endW.alignMode = Widget.AlignMode.ON_WINDOW_RESIZE;
        this.battleEndLabel = this.addLabel(this.battleEndBox, '', 0, 0, 22, new Color(255, 220, 120)).getComponent(Label)!;
        this.addButton(this.battleEndBox, UI.confirm, 0, -60, () => this.onBattleEndConfirm());
    }

    private addEdit(parent: Node, placeholder: string, y: number, width: number): EditBox {
        const n = new Node('Edit');
        n.parent = parent;
        n.setPosition(0, y, 0);
        n.addComponent(UITransform).setContentSize(width, 44);
        const eb = n.addComponent(EditBox);
        eb.placeholder = placeholder;
        eb.fontSize = 20;
        applyEditBoxFont(eb);
        return eb;
    }

    private addButton(parent: Node, text: string, x: number, y: number, cb: () => void): Button {
        const w = 140;
        const h = 44;
        const n = new Node(`Btn_${text}`);
        n.parent = parent;
        n.setPosition(x, y, 0);
        n.addComponent(UITransform).setContentSize(w, h);
        const g = n.addComponent(Graphics);
        g.fillColor = new Color(51, 65, 85, 255);
        g.rect(-w / 2, -h / 2, w, h);
        g.fill();
        const labelNode = new Node('Label');
        labelNode.parent = n;
        labelNode.addComponent(UITransform).setContentSize(w, h);
        const label = labelNode.addComponent(Label);
        label.string = text;
        label.fontSize = 20;
        label.color = new Color(226, 232, 240);
        label.horizontalAlign = Label.HorizontalAlign.CENTER;
        label.verticalAlign = Label.VerticalAlign.CENTER;
        applyUiFont(label);
        const btn = n.addComponent(Button);
        btn.transition = Button.Transition.SCALE;
        btn.zoomScale = 1.05;
        btn.target = n;
        n.on(Button.EventType.CLICK, cb, this);
        return btn;
    }

    private addLabel(parent: Node, text: string, x: number, y: number, size: number, color: Color): Node {
        const n = new Node('Label');
        n.parent = parent;
        n.setPosition(x, y, 0);
        n.addComponent(UITransform).setContentSize(400, 40);
        const lb = n.addComponent(Label);
        lb.string = text;
        lb.fontSize = size;
        lb.color = color;
        applyUiFont(lb);
        return n;
    }

    private handleEvent(ev: GameEvent) {
        switch (ev.type) {
            case 'connected':
                this.setStatus(UI.connectedPleaseLogin);
                break;
            case 'disconnected':
                this.setStatus(UI.disconnected);
                this.loginPanel.active = true;
                this.hallPanel.active = false;
                this.battlePanel.active = false;
                break;
            case 'login_ok':
                this.setStatus(loggedInStatus(ev.userId));
                this.loginPanel.active = false;
                this.hallPanel.active = true;
                break;
            case 'login_fail':
                this.setStatus(loginFailedStatus(ev.reason));
                break;
            case 'lobby':
            case 'frame':
                this.renderMap();
                this.renderPlayerList();
                break;
            case 'set_name_ok':
                this.nameEdit.string = ev.name;
                this.appendLog(setNameOkLog(ev.name));
                break;
            case 'battle_start':
                this.showBattle(ev.battle);
                break;
            case 'battle_resolve':
                this.onBattleResolve(ev.msg);
                break;
            case 'battle_end':
                this.showBattleEnd(ev.msg);
                break;
            case 'battle_event':
                this.appendLog(ev.text);
                break;
            case 'log':
                this.appendLog(`[${ev.level}] ${ev.text}`);
                if (!this.state.loggedIn) {
                    this.setStatus(ev.text);
                }
                break;
            default:
                break;
        }
        this.refreshUi();
    }

    private tryMove(inputBits: number, dirName: string) {
        if (!this.client.connected || !this.state.loggedIn) {
            this.appendLog(UI.notLoggedIn);
            return;
        }
        if (this.state.inBattle) {
            this.appendLog(UI.cannotMoveInBattle);
            return;
        }
        const my = this.state.getMyState();
        if (!my) {
            this.appendLog(UI.noPosition);
            return;
        }
        if (this.state.pendingMoveFrameId != null) {
            this.appendLog(waitConfirmLog(dirName));
            return;
        }
        const next = MapLogic.nextPos(my.x, my.y, inputBits);
        if (!MapLogic.canWalk(
            this.state.playerStates,
            this.state.mapObjects,
            next.x,
            next.y,
            my.floor,
            my.has_key,
        )) {
            this.appendLog(cannotMoveLog(dirName));
            return;
        }
        this.client.sendMove(inputBits, this.state.frameId);
        this.state.pendingMoveFrameId = this.state.frameId;
        this.appendLog(moveLog(dirName, this.state.frameId));
    }

    private renderMap() {
        const g = this.mapGraphics;
        g.clear();
        const my = this.state.getMyState();
        const floor = my ? my.floor : 1;
        const players = this.state.getPlayersForRender();
        const step = TILE + GAP;

        for (let y = 0; y < MAP_SIZE; y++) {
            for (let x = 0; x < MAP_SIZE; x++) {
                const px = x * step;
                const py = (MAP_SIZE - 1 - y) * step;
                let color = new Color(30, 41, 59);
                const obj = MapLogic.getMapObjAt(this.state.mapObjects, x, y, floor);
                if (obj) {
                    if (obj.type === 'wall') color = new Color(71, 85, 105);
                    else if (obj.type === 'monster') color = new Color(190, 60, 60);
                    else if (obj.type === 'key') color = new Color(250, 204, 21);
                    else if (obj.type === 'door_locked') color = new Color(120, 80, 40);
                    else if (obj.type === 'stair_up' || obj.type === 'stair_down') color = new Color(56, 189, 248);
                    else if (obj.type === 'bonfire') color = new Color(249, 115, 22);
                }
                g.fillColor = color;
                g.rect(px, py, TILE, TILE);
                g.fill();
            }
        }

        for (const p of players) {
            const pf = Number.isFinite(p.floor) ? p.floor : 1;
            if (pf !== floor) continue;
            const px = p.x * step + 8;
            const py = (MAP_SIZE - 1 - p.y) * step + 8;
            g.fillColor = p.user_id === this.state.userId ? new Color(52, 211, 153) : new Color(96, 165, 250);
            g.circle(px + 14, py + 14, 12);
            g.fill();
        }
    }

    private renderPlayerList() {
        const lines = this.state.getPlayersForRender().map((p: PlayerState) => {
            const tag = p.user_id === this.state.userId ? '*' : '';
            return `${tag}${p.name || p.user_id} (${p.x},${p.y}) F${p.floor} HP${p.hp}`;
        });
        this.playerListLabel.string = lines.length ? lines.join('\n') : UI.noPlayers;
    }

    private showBattle(battle: BattleState) {
        this.battlePanel.active = true;
        this.state.battleDragPath = [];
        this.battleDragging = false;
        this.battleHoverCell = null;
        this.battleLastSubmitBoard = null;
        this.battleBoardRenderOverride = null;
        this.battleExplodeSet = null;
        this.battleFallSet = null;
        this.battleResolveAnimGen += 1;
        this.battleEndBox.active = false;
        if (this.battleDragFloater) {
            this.battleDragFloater.active = false;
        }
        const redraw = () => {
            if (!this.state.inBattle) {
                return;
            }
            this.renderBattle();
            this.renderBattleInfo();
        };
        if (battle.board_orbs.length === 0) {
            GameLog.append('[WARN] battle board empty (board_orbs length 0)');
        }
        redraw();
        preloadBattleOrbs(() => redraw());
        if (this.battleTimer != null) clearInterval(this.battleTimer);
        this.battleTimer = setInterval(() => {
            if (!this.state.inBattle || !this.state.battleState) {
                if (this.battleTimer != null) clearInterval(this.battleTimer);
                return;
            }
            const b = this.state.battleState;
            const deadline = Number(b.deadline_ms || 0);
            if (deadline > 0 && Date.now() >= deadline && !this.state.battleSubmitting) {
                if (this.state.battleDragPath.length > 0) {
                    this.submitBattle();
                }
            }
            this.renderBattleInfo();
        }, 100) as unknown as number;
    }

    private renderBattleInfo() {
        const b = this.state.battleState;
        if (!b) return;
        const left = b.deadline_ms && b.deadline_ms > 0
            ? Math.max(0, b.deadline_ms - Date.now()) / 1000
            : (b.move_time_limit_ms || 0) / 1000;
        this.battleInfoLabel.string = battleInfoText(
            b.monster_name,
            b.monster_hp,
            b.monster_hp_max || b.monster_hp,
            b.player_hp,
            b.player_hp_max || b.player_hp,
            left,
        );
    }

    private getBattleLayout(): BattleLayout | null {
        const b = this.state.battleState;
        if (!b) {
            return null;
        }
        const cell = BATTLE_CELL;
        const gap = BATTLE_GAP;
        const step = cell + gap;
        const w = b.board_width;
        const h = b.board_height;
        return {
            w,
            h,
            cell,
            gap,
            step,
            totalW: w * step - gap,
            totalH: h * step - gap,
        };
    }

    /** Cell center in board local space (anchor 0.5,0.5 at board center). */
    private battleCellCenter(x: number, y: number, layout: BattleLayout) {
        const ox = -layout.totalW / 2;
        const oy = layout.totalH / 2;
        return {
            cx: ox + x * layout.step + layout.cell / 2,
            cy: oy - y * layout.step - layout.cell / 2,
        };
    }

    private ensureBattleOrbPool(cellCount: number) {
        while (this.battleOrbSlots.length < cellCount) {
            const node = new Node(`Orb_${this.battleOrbSlots.length}`);
            node.parent = this.battleOrbLayer;
            const ui = node.addComponent(UITransform);
            ui.setContentSize(BATTLE_ORB_DISPLAY, BATTLE_ORB_DISPLAY);
            ui.setAnchorPoint(0.5, 0.5);
            const mask = node.addComponent(Mask);
            mask.type = Mask.Type.GRAPHICS_ELLIPSE;

            const spriteNode = new Node('Sprite');
            spriteNode.parent = node;
            const spUi = spriteNode.addComponent(UITransform);
            spUi.setContentSize(BATTLE_ORB_DISPLAY, BATTLE_ORB_DISPLAY);
            spUi.setAnchorPoint(0.5, 0.5);
            const sprite = spriteNode.addComponent(Sprite);
            this.applyOrbSpriteSettings(sprite);
            this.battleOrbSlots.push({ node, sprite });
        }
    }

    private applyOrbSpriteSettings(sprite: Sprite) {
        sprite.sizeMode = Sprite.SizeMode.CUSTOM;
        sprite.color = Color.WHITE;
    }

    private orbFallbackColor(orbId: number): Color {
        const colors = [
            new Color(60, 60, 60),
            new Color(239, 68, 68),
            new Color(34, 197, 94),
            new Color(59, 130, 246),
            new Color(234, 179, 8),
            new Color(168, 85, 247),
            new Color(236, 72, 153),
        ];
        const id = orbId >= 1 && orbId <= 6 ? orbId : 0;
        return colors[id] ?? colors[0];
    }

    private getBattleSwappedOrbs(base: number[], path: BattleOrbPos[], layout: BattleLayout): number[] {
        const preview = base.slice();
        if (path.length < 2) {
            return preview;
        }
        const idx = (x: number, y: number) => y * layout.w + x;
        for (let i = 1; i < path.length; i++) {
            const a = path[i - 1];
            const c = path[i];
            const ia = idx(a.x, a.y);
            const ib = idx(c.x, c.y);
            const t = preview[ia];
            preview[ia] = preview[ib];
            preview[ib] = t;
        }
        return preview;
    }

    /** Drag preview: swap along path, hide orb under finger (matches web tester). */
    private getBattlePreviewOrbs(
        base: number[],
        path: BattleOrbPos[],
        layout: BattleLayout,
        hideDragTail: boolean,
    ): number[] {
        const preview = this.getBattleSwappedOrbs(base, path, layout);
        if (hideDragTail && path.length > 0) {
            const tail = path[path.length - 1];
            preview[tail.y * layout.w + tail.x] = 0;
        }
        return preview;
    }

    private drawBattleOrbCells(layout: BattleLayout, orbs: number[]) {
        if (battleOrbsReady()) {
            this.battleOrbGfx.clear();
            return;
        }
        const g = this.battleOrbGfx;
        g.clear();
        for (let y = 0; y < layout.h; y++) {
            for (let x = 0; x < layout.w; x++) {
                const idx = y * layout.w + x;
                const val = Number(orbs[idx] || 0);
                if (val <= 0) {
                    continue;
                }
                const { cx, cy } = this.battleCellCenter(x, y, layout);
                g.fillColor = this.orbFallbackColor(val);
                g.rect(cx - layout.cell / 2, cy - layout.cell / 2, layout.cell, layout.cell);
                g.fill();
            }
        }
    }

    private updateBattleOrbSprites(layout: BattleLayout, displayOrbs: number[]) {
        const cellCount = layout.w * layout.h;
        this.ensureBattleOrbPool(cellCount);
        const useSprites = battleOrbsReady();

        for (let i = 0; i < cellCount; i++) {
            const slot = this.battleOrbSlots[i];
            const x = i % layout.w;
            const y = Math.floor(i / layout.w);
            const val = Number(displayOrbs[i] || 0);
            const { cx, cy } = this.battleCellCenter(x, y, layout);
            slot.node.setPosition(cx, cy, 0);

            const sf = val > 0 ? getOrbSpriteFrame(val) : null;
            if (useSprites && sf) {
                slot.node.active = true;
                slot.sprite.enabled = true;
                slot.sprite.spriteFrame = sf;
                this.applyOrbSpriteSettings(slot.sprite);
                if (this.battleExplodeSet?.has(i)) {
                    slot.node.setScale(0.25, 0.25, 1);
                    slot.sprite.color = new Color(255, 255, 255, 64);
                } else {
                    slot.node.setScale(1, 1, 1);
                    slot.sprite.color = Color.WHITE;
                }
            } else if (val > 0) {
                slot.node.active = false;
            } else {
                slot.node.active = false;
            }
        }
        for (let i = cellCount; i < this.battleOrbSlots.length; i++) {
            this.battleOrbSlots[i].node.active = false;
        }
    }

    private updateBattleDragFloater(local: Vec3) {
        const path = this.state.battleDragPath;
        const b = this.state.battleState;
        const layout = this.getBattleLayout();
        if (!this.battleDragging || path.length === 0 || !b || !layout || !battleOrbsReady()) {
            this.battleDragFloater.active = false;
            return;
        }
        const start = path[0];
        const startIdx = start.y * layout.w + start.x;
        const orbId = Number(b.board_orbs[startIdx] || 0);
        const sf = getOrbSpriteFrame(orbId);
        if (!sf || orbId <= 0) {
            this.battleDragFloater.active = false;
            return;
        }
        this.battleDragFloater.active = true;
        this.battleDragFloater.setPosition(local.x, local.y, 0);
        this.battleDragFloater.setScale(1.12, 1.12, 1);
        this.battleDragFloaterSprite.spriteFrame = sf;
        this.battleDragFloaterSprite.color = Color.WHITE;
        this.applyOrbSpriteSettings(this.battleDragFloaterSprite);
    }

    private renderBattle() {
        const layout = this.getBattleLayout();
        const b = this.state.battleState;
        if (!layout || !b) {
            return;
        }

        const boardUi = this.battleBoardNode.getComponent(UITransform)!;
        boardUi.setContentSize(layout.totalW + 16, layout.totalH + 16);

        const path = this.state.battleDragPath;
        const hideTail = this.battleDragging && path.length > 0;
        const displayOrbs = this.battleBoardRenderOverride
            ?? this.getBattlePreviewOrbs(b.board_orbs, path, layout, hideTail);

        this.drawBattleOrbCells(layout, displayOrbs);
        this.updateBattleOrbSprites(layout, displayOrbs);
    }

    private battleCellFromTouch(localX: number, localY: number): BattleOrbPos | null {
        const layout = this.getBattleLayout();
        if (!layout) {
            return null;
        }
        const ox = -layout.totalW / 2;
        const oy = layout.totalH / 2;
        const rx = localX - ox;
        const ry = oy - localY;
        if (rx < 0 || ry < 0 || rx >= layout.totalW || ry >= layout.totalH) {
            return null;
        }
        const x = Math.floor(rx / layout.step);
        const y = Math.floor(ry / layout.step);
        if (x < 0 || x >= layout.w || y < 0 || y >= layout.h) {
            return null;
        }
        const lx = rx - x * layout.step;
        const ly = ry - y * layout.step;
        if (lx < 0 || lx >= layout.cell || ly < 0 || ly >= layout.cell) {
            return null;
        }
        return { x, y };
    }

    private onBattleTouch(ev: EventTouch, start: boolean) {
        if (!this.state.inBattle || !this.state.battleState || this.state.battleEndPending) {
            return;
        }
        const b = this.state.battleState;
        const layout = this.getBattleLayout();
        if (!layout) {
            return;
        }
        const board = this.battleBoardNode;
        const tr = board.getComponent(UITransform)!;
        const ui = ev.getUILocation();
        const local = tr.convertToNodeSpaceAR(new Vec3(ui.x, ui.y, 0));
        const cell = this.battleCellFromTouch(local.x, local.y);

        if (!b.deadline_ms && cell) {
            b.deadline_ms = Date.now() + (b.move_time_limit_ms || 6000);
        }

        if (start) {
            if (!cell) {
                return;
            }
            this.battleDragging = true;
            this.battleHoverCell = cell;
            this.state.battleDragPath = [cell];
        } else if (cell) {
            if (
                !this.battleHoverCell
                || this.battleHoverCell.x !== cell.x
                || this.battleHoverCell.y !== cell.y
            ) {
                this.battleHoverCell = cell;
                this.extendBattlePathTo(cell);
            }
        }

        this.updateBattleDragFloater(local);
        this.renderBattle();
        this.renderBattleInfo();
    }

    private onBattleTouchEnd() {
        this.battleDragFloater.active = false;
        if (!this.battleDragging) {
            return;
        }
        this.battleDragging = false;
        this.battleHoverCell = null;
        if (this.state.battleEndPending) {
            this.state.battleDragPath = [];
            this.renderBattle();
            return;
        }
        if (!this.state.inBattle || !this.state.battleState) {
            this.state.battleDragPath = [];
            this.renderBattle();
            return;
        }
        if (this.state.battleDragPath.length >= 1) {
            this.submitBattle();
        } else {
            this.renderBattle();
        }
    }

    /** One adjacent step per hover (same as web frame_sync_tester). */
    private extendBattlePathTo(target: BattleOrbPos) {
        const path = this.state.battleDragPath;
        const last = path[path.length - 1];
        if (!last) {
            return;
        }
        if (last.x === target.x && last.y === target.y) {
            return;
        }
        const dx = Math.abs(last.x - target.x);
        const dy = Math.abs(last.y - target.y);
        if (dx + dy !== 1) {
            return;
        }
        if (path.some((p) => p.x === target.x && p.y === target.y)) {
            return;
        }
        path.push({ x: target.x, y: target.y });
    }

    private submitBattle() {
        if (!this.state.inBattle || !this.state.battleState) return;
        if (this.state.battleDragPath.length < 1) {
            this.appendLog(UI.emptyPath);
            return;
        }
        const layout = this.getBattleLayout();
        const b = this.state.battleState;
        if (layout && b) {
            this.battleLastSubmitBoard = this.getBattleSwappedOrbs(
                b.board_orbs,
                this.state.battleDragPath,
                layout,
            );
        }
        this.state.battleSubmitting = true;
        this.client.submitBattlePath(this.state.battleDragPath.slice());
        this.state.battleDragPath = [];
        this.battleDragFloater.active = false;
        this.renderBattle();
    }

    private onBattleResolve(msg: Record<string, unknown>) {
        this.renderBattleInfo();
        const b = this.state.battleState;
        if (!b) {
            return;
        }
        const oldBoard = this.battleLastSubmitBoard
            ? this.battleLastSubmitBoard.slice()
            : b.board_orbs.slice();
        const raw = msg.board_orbs ?? msg.boardOrbs;
        const newBoard = Array.isArray(raw)
            ? (raw as number[]).map((v) => Number(v))
            : b.board_orbs.slice();
        this.battleLastSubmitBoard = null;
        const cleared = Number(msg.cleared_orb_count ?? msg.clearedOrbCount ?? 0);
        this.startBattleResolveAnimation(oldBoard, newBoard, cleared);
    }

    private calcBattleClearedSet(board: number[], w: number, h: number): Set<number> {
        const cleared = new Set<number>();
        if (!w || !h || board.length < w * h) {
            return cleared;
        }
        const work = board.map((v) => Number(v || 0));
        const idx = (x: number, y: number) => y * w + x;
        while (true) {
            const mark: boolean[] = new Array(w * h).fill(false);
            let any = false;
            for (let y = 0; y < h; y++) {
                let x = 0;
                while (x < w) {
                    const c = work[idx(x, y)];
                    if (!c) {
                        x += 1;
                        continue;
                    }
                    let j = x + 1;
                    while (j < w && work[idx(j, y)] === c) {
                        j += 1;
                    }
                    if (j - x >= 3) {
                        any = true;
                        for (let k = x; k < j; k++) {
                            mark[idx(k, y)] = true;
                        }
                    }
                    x = j;
                }
            }
            for (let x = 0; x < w; x++) {
                let y = 0;
                while (y < h) {
                    const c = work[idx(x, y)];
                    if (!c) {
                        y += 1;
                        continue;
                    }
                    let j = y + 1;
                    while (j < h && work[idx(x, j)] === c) {
                        j += 1;
                    }
                    if (j - y >= 3) {
                        any = true;
                        for (let k = y; k < j; k++) {
                            mark[idx(x, k)] = true;
                        }
                    }
                    y = j;
                }
            }
            if (!any) {
                break;
            }
            for (let i = 0; i < mark.length; i++) {
                if (mark[i]) {
                    cleared.add(i);
                    work[i] = 0;
                }
            }
        }
        return cleared;
    }

    private startBattleResolveAnimation(oldBoard: number[], newBoard: number[], clearedCount: number) {
        const b = this.state.battleState;
        const layout = this.getBattleLayout();
        if (!b || !layout || oldBoard.length !== newBoard.length) {
            this.battleBoardRenderOverride = null;
            this.battleExplodeSet = null;
            this.battleFallSet = null;
            this.renderBattle();
            return;
        }
        const w = layout.w;
        const h = layout.h;
        let explode = this.calcBattleClearedSet(oldBoard, w, h);
        const fall = new Set<number>();
        for (let i = 0; i < oldBoard.length; i++) {
            const ov = Number(oldBoard[i] || 0);
            const nv = Number(newBoard[i] || 0);
            if (nv !== 0 && ov !== nv) {
                fall.add(i);
            }
        }
        if (clearedCount > 0 && explode.size > clearedCount) {
            const clipped = new Set<number>();
            let keep = 0;
            explode.forEach((v) => {
                if (keep < clearedCount) {
                    clipped.add(v);
                    keep += 1;
                }
            });
            explode = clipped;
        }

        const gen = ++this.battleResolveAnimGen;
        this.battleBoardRenderOverride = oldBoard.slice();
        this.battleExplodeSet = explode;
        this.battleFallSet = null;
        this.renderBattle();

        this.scheduleOnce(() => {
            if (gen !== this.battleResolveAnimGen) {
                return;
            }
            this.battleBoardRenderOverride = newBoard.slice();
            this.battleExplodeSet = null;
            this.battleFallSet = fall;
            this.renderBattle();
            this.playBattleFallTweens(layout, fall);
            this.scheduleOnce(() => {
                if (gen !== this.battleResolveAnimGen) {
                    return;
                }
                this.battleBoardRenderOverride = null;
                this.battleFallSet = null;
                this.renderBattle();
            }, 0.42);
        }, 0.36);
    }

    private playBattleFallTweens(layout: BattleLayout, fall: Set<number>) {
        if (fall.size === 0) {
            return;
        }
        for (const i of fall) {
            const slot = this.battleOrbSlots[i];
            if (!slot || !slot.node.active) {
                continue;
            }
            const x = i % layout.w;
            const y = Math.floor(i / layout.w);
            const { cx, cy } = this.battleCellCenter(x, y, layout);
            slot.node.setPosition(cx, cy + 18, 0);
            tween(slot.node)
                .to(0.38, { position: new Vec3(cx, cy, 0) }, { easing: 'quadOut' })
                .start();
        }
    }

    private showBattleEnd(msg: Record<string, unknown>) {
        const b = this.state.battleState;
        const victory = Boolean(msg.victory);
        const exp = Number(msg.reward_exp || 0);
        this.battleEndBox.active = true;
        this.battleEndLabel.string = victory
            ? battleVictoryText(exp)
            : battleDefeatText(b?.monster_name || UI.monsterFallback);
    }

    private onBattleEndConfirm() {
        if (this.state.defeatedLocked) {
            this.state.defeatedLocked = false;
            this.client.resetPlayer();
        }
        this.state.leaveBattle();
        this.battlePanel.active = false;
        this.battleEndBox.active = false;
    }

    private setStatus(text: string) {
        if (this.statusLabel) this.statusLabel.string = text;
    }

    private appendLog(line: string) {
        GameLog.append(line);
        if (!this.logEdit) {
            return;
        }
        this.logEdit.string = GameLog.getText();
    }

    private refreshUi() {
        const inHall = this.state.loggedIn && !this.state.inBattle;
        this.loginPanel.active = !inHall && !this.state.inBattle;
        this.hallPanel.active = inHall;
        if (this.state.playerName) {
            this.nameEdit.string = this.state.playerName;
        }
    }
}
