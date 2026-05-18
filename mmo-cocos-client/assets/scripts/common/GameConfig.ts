import { sys } from 'cc';
import { DEFAULT_SERVER_HOST, DEFAULT_SERVER_PORT } from './MsgIds';
import { UI } from './UiStrings';

const STORAGE_ACCOUNT = 'mmo_account';
const STORAGE_PASSWORD = 'mmo_password';
const STORAGE_HOST = 'mmo_server_host';
const STORAGE_PORT = 'mmo_server_port';

export class GameConfig {
    serverHost = DEFAULT_SERVER_HOST;
    serverPort = DEFAULT_SERVER_PORT;
    account = 'test';
    password = '123456';

    loadFromStorage() {
        if (typeof localStorage === 'undefined') {
            return;
        }
        const host = localStorage.getItem(STORAGE_HOST);
        const port = localStorage.getItem(STORAGE_PORT);
        const acc = localStorage.getItem(STORAGE_ACCOUNT);
        const pwd = localStorage.getItem(STORAGE_PASSWORD);
        if (host) {
            this.serverHost = host;
        }
        if (port) {
            const p = parseInt(port, 10);
            if (!Number.isNaN(p)) {
                this.serverPort = p;
            }
        }
        if (acc) {
            this.account = acc;
        }
        if (pwd) {
            this.password = pwd;
        }
    }

    saveLogin(account: string, password: string) {
        this.account = account;
        this.password = password;
        if (typeof localStorage === 'undefined') {
            return;
        }
        localStorage.setItem(STORAGE_ACCOUNT, account);
        localStorage.setItem(STORAGE_PASSWORD, password);
        localStorage.setItem(STORAGE_HOST, this.serverHost);
        localStorage.setItem(STORAGE_PORT, String(this.serverPort));
    }

    getPlatformHint(): string {
        if (sys.isNative) {
            return `Native (${sys.platform})`;
        }
        if (sys.isBrowser) {
            return UI.platformBrowser;
        }
        return 'Unknown';
    }
}
