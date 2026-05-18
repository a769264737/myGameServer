# Rewrite UiStrings.ts as UTF-8 with BOM (avoids GBK corruption on Windows).
$ErrorActionPreference = 'Stop'
$Out = Join-Path (Split-Path -Parent $PSScriptRoot) 'assets\scripts\common\UiStrings.ts'
$content = @'
/** UI strings - UTF-8. All Chinese text lives here only. */
export const UI = {
    accountPh: '账号',
    passwordPh: '密码',
    connect: '连接',
    login: '登录',
    disconnect: '断开',
    loginHint: '直连 mmo_server (TCP 5000)，预览无法联网，请构建 Windows 原生包',
    roleNamePh: '角色名',
    setName: '设置名称',
    resetRole: '重置角色',
    onlinePlayers: '在线玩家',
    noPlayers: '暂无玩家',
    up: '上',
    down: '下',
    left: '左',
    right: '右',
    submitPath: '提交路径',
    confirm: '确定',
    statusGame: 'MMO 游戏',
    platformBrowser: '浏览器/编辑器（需构建原生包）',
    copyLog: '复制日志',
    openLog: '打开日志',
    logOpenedNotepad: '已用记事本打开日志文件',
    logCopied: '日志已复制到剪贴板',
    logFileHint: '日志文件: ',
    logCopyHintFile: '无法复制，请打开下方日志文件',
    connecting: '正在连接...',
    connectedPleaseLogin: '已连接，请登录',
    disconnected: '连接断开',
    loggedInPrefix: '已登录 user_id=',
    loginFailedPrefix: '登录失败: ',
    setNameOkPrefix: '设置名称成功: ',
    notLoggedIn: '未登录',
    cannotMoveInBattle: '战斗中无法移动',
    noPosition: '尚无坐标',
    waitConfirmPrefix: '等待服务器确认: ',
    cannotMovePrefix: '无法移动: ',
    movePrefix: '移动 ',
    emptyPath: '路径为空',
    victoryPrefix: '胜利！获得经验 ',
    defeatPrefix: '失败！被 ',
    defeatedBySuffix: ' 击败',
    monsterFallback: '怪物',
    battleMonsterLine: '怪物 ',
    battlePlayerHp: '玩家 HP ',
    battleRemain: '  剩余 ',
    warnNoTcpPlugin: '当前环境无 TCP 插件。请使用 Creator 构建 Windows/Android/iOS 原生包运行。',
    errNativeTcp: '原生 TCP 不可用。菜单：项目 -> 构建发布 -> Windows/Android',
    tcpConnectedPrefix: 'TCP 已连接 ',
    tcpConnectFailed: 'TCP 连接失败，请确认 mmo_server 已启动',
    connectionLost: '连接已断开',
    notConnectedSend: '未连接，无法发送',
    sendFailed: '发送失败',
    enterAccountPassword: '请输入账号和密码',
    sendLoginPrefix: '发送登录: ',
    decodeFailedPrefix: '解码失败: ',
    loginOkPrefix: '登录成功 user_id=',
    loginErrPrefix: '登录失败: ',
    loginNoResponse:
        '登录无响应: 请用 scripts\\start_server.ps1 启动服务端 (MMO_SKIP_MONGO=1), 账号 test / 123456',
    enterBattlePrefix: '进入战斗 ',
    battleResolveFailedPrefix: '战斗结算失败: ',
    battlePlayer: '玩家',
    battleTarget: '目标',
    battleAttack: '攻击',
    battleDamage: ' 伤害',
    battleKilled: ' 消灭了 ',
    battleDefeatedBy: ' 被 ',
    battleDefeatEnd: ' 击败',
} as const;

export function loggedInStatus(userId: number): string {
    return `${UI.loggedInPrefix}${userId}`;
}

export function loginFailedStatus(reason: string): string {
    return `${UI.loginFailedPrefix}${reason}`;
}

export function setNameOkLog(name: string): string {
    return `${UI.setNameOkPrefix}${name}`;
}

export function waitConfirmLog(dirName: string): string {
    return `${UI.waitConfirmPrefix}${dirName}`;
}

export function cannotMoveLog(dirName: string): string {
    return `${UI.cannotMovePrefix}${dirName}`;
}

export function moveLog(dirName: string, frameId: number): string {
    return `${UI.movePrefix}${dirName} frame=${frameId}`;
}

export function battleInfoText(
    monsterName: string,
    monsterHp: number,
    monsterHpMax: number,
    playerHp: number,
    playerHpMax: number,
    secondsLeft: number,
): string {
    return (
        `${UI.battleMonsterLine}${monsterName} HP ${monsterHp}/${monsterHpMax}\n` +
        `${UI.battlePlayerHp}${playerHp}/${playerHpMax}${UI.battleRemain}${secondsLeft.toFixed(1)}s`
    );
}

export function battleVictoryText(exp: number): string {
    return `${UI.victoryPrefix}${exp}`;
}

export function battleDefeatText(monsterName: string): string {
    return `${UI.defeatPrefix}${monsterName || UI.monsterFallback}${UI.defeatedBySuffix}`;
}

export function tcpConnectedLog(host: string, port: number): string {
    return `${UI.tcpConnectedPrefix}${host}:${port}`;
}

export function sendLoginLog(account: string): string {
    return `${UI.sendLoginPrefix}${account}`;
}

export function decodeFailedLog(message: string): string {
    return `${UI.decodeFailedPrefix}${message}`;
}

export function loginOkLog(userId: number): string {
    return `${UI.loginOkPrefix}${userId}`;
}

export function loginErrLog(reason: unknown): string {
    return `${UI.loginErrPrefix}${reason}`;
}

export function enterBattleLog(name: string): string {
    return `${UI.enterBattlePrefix}${name}`;
}

export function battleResolveFailedLog(reason: unknown): string {
    return `${UI.battleResolveFailedPrefix}${reason}`;
}
'@
$utf8Bom = New-Object System.Text.UTF8Encoding $true
[System.IO.File]::WriteAllText($Out, $content, $utf8Bom)
Write-Host "OK: $Out (UTF-8 BOM)"
