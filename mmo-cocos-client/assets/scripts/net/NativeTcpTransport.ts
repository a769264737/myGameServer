import { NATIVE } from 'cc/env';
import { ITransport } from './ITransport';

declare global {
    // eslint-disable-next-line no-var
    var MmoTcp: {
        connect(host: string, port: number): boolean;
        close(): void;
        isConnected(): boolean;
        send(buf: ArrayBuffer): boolean;
        poll(): ArrayBuffer[];
        copyText?: (text: string) => boolean;
        getDesktopLogPath?: () => string;
        openLogFile?: (path?: string) => boolean;
    } | undefined;
}

function getMmoTcpApi() {
    if (typeof globalThis.MmoTcp !== 'undefined') {
        return globalThis.MmoTcp;
    }
    const jsb = (globalThis as { jsb?: { MmoTcp?: typeof globalThis.MmoTcp } }).jsb;
    return jsb?.MmoTcp;
}

/** Native TCP via JSB plugin (Windows / Android / iOS / macOS / Linux). */
export class NativeTcpTransport implements ITransport {
    readonly name = 'tcp-native';

    static isAvailable(): boolean {
        return NATIVE && getMmoTcpApi() != null;
    }

    connect(host: string, port: number): boolean {
        return getMmoTcpApi()?.connect(host, port) ?? false;
    }

    disconnect(): void {
        getMmoTcpApi()?.close();
    }

    isConnected(): boolean {
        return getMmoTcpApi()?.isConnected() ?? false;
    }

    send(packet: Uint8Array): boolean {
        const api = getMmoTcpApi();
        if (!api) {
            return false;
        }
        // Copy bytes into a standalone ArrayBuffer (JSB send is picky about views).
        const copy = new Uint8Array(packet.length);
        copy.set(packet);
        return api.send(copy.buffer);
    }

    /** Each item is a serialized mmo.net.Envelope (native strips the 4-byte length prefix). */
    poll(): Uint8Array[] {
        const api = getMmoTcpApi();
        if (!api) {
            return [];
        }
        const raw = api.poll();
        const out: Uint8Array[] = [];
        for (let i = 0; i < raw.length; i++) {
            out.push(new Uint8Array(raw[i]));
        }
        return out;
    }
}
