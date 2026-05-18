import { native, sys } from 'cc';
import { NATIVE } from 'cc/env';

const LOG_FILE_NAME = 'mmo_game.log';
const MAX_LINES = 200;

type MmoTcpLogApi = {
    copyText?: (text: string) => boolean;
    getDesktopLogPath?: () => string;
    openLogFile?: (path?: string) => boolean;
};

function getMmoTcpLogApi(): MmoTcpLogApi | undefined {
    const g = globalThis as { MmoTcp?: MmoTcpLogApi; jsb?: { MmoTcp?: MmoTcpLogApi } };
    return g.MmoTcp ?? g.jsb?.MmoTcp;
}

/** In-game log + files on disk for debugging. */
export class GameLog {
    private static lines: string[] = [];
    private static lastSavedPath = '';

    static getFilePath(): string {
        if (NATIVE && native?.fileUtils?.getWritablePath) {
            const base = native.fileUtils.getWritablePath();
            const sep = base.endsWith('/') || base.endsWith('\\') ? '' : '/';
            return `${base}${sep}${LOG_FILE_NAME}`;
        }
        return '';
    }

    static getDesktopPath(): string {
        const api = getMmoTcpLogApi();
        if (api?.getDesktopLogPath) {
            const p = api.getDesktopLogPath();
            if (p) {
                return p;
            }
        }
        return '';
    }

    /** Best path to open manually (Desktop first). */
    static getPreferredPath(): string {
        return GameLog.getDesktopPath() || GameLog.getFilePath() || GameLog.lastSavedPath;
    }

    static getText(): string {
        return GameLog.lines.join('\n');
    }

    static append(line: string) {
        const stamp = new Date().toLocaleTimeString();
        const full = `${stamp} ${line}`;
        GameLog.lines.push(full);
        if (GameLog.lines.length > MAX_LINES) {
            GameLog.lines.shift();
        }
        console.log(full);
        GameLog.writeAllFiles();
    }

    static writeAllFiles() {
        const text = GameLog.getText();
        const paths = [GameLog.getDesktopPath(), GameLog.getFilePath()].filter((p) => !!p);
        for (let i = 0; i < paths.length; i++) {
            GameLog.writeToPath(paths[i], text);
        }
    }

    private static writeToPath(path: string, text: string) {
        if (!path || !native?.fileUtils?.writeStringToFile) {
            return;
        }
        try {
            if (native.fileUtils.writeStringToFile(text, path)) {
                GameLog.lastSavedPath = path;
            }
        } catch (e) {
            console.error('[GameLog] write failed:', path, e);
        }
    }

    /** Windows native: Win32 clipboard. */
    static copyToClipboard(): boolean {
        const text = GameLog.getText();
        if (!text) {
            return false;
        }
        GameLog.writeAllFiles();

        const api = getMmoTcpLogApi();
        if (api?.copyText) {
            try {
                if (api.copyText(text)) {
                    return true;
                }
            } catch (e) {
                console.warn('[GameLog] MmoTcp.copyText failed', e);
            }
        }

        try {
            if (typeof sys.copyTextToClipboard === 'function') {
                sys.copyTextToClipboard(text);
                return true;
            }
        } catch (e) {
            console.warn('[GameLog] sys.copyTextToClipboard failed', e);
        }

        return false;
    }

    /** Open log in Notepad (Windows native). */
    static openInEditor(): boolean {
        GameLog.writeAllFiles();
        const path = GameLog.getPreferredPath();
        const api = getMmoTcpLogApi();
        if (api?.openLogFile) {
            try {
                if (api.openLogFile(path || undefined)) {
                    return true;
                }
            } catch (e) {
                console.warn('[GameLog] openLogFile failed', e);
            }
        }
        if (path) {
            try {
                sys.openURL(`file:///${path.replace(/\\/g, '/')}`);
                return true;
            } catch (e) {
                console.warn('[GameLog] sys.openURL failed', e);
            }
        }
        return false;
    }
}
