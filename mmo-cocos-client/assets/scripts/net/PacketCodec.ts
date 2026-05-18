import { Proto } from '../proto/ProtoRegistry';

const MAX_PACKET = 8 * 1024 * 1024;

/** 4-byte BE length + protobuf Envelope body (same as server PacketCodec). */
export class PacketCodec {
    static encode(msgId: number, payload: Uint8Array, timestampMs = Date.now()): Uint8Array {
        const body = Proto.Envelope.encode(
            Proto.Envelope.create({ msgId, payload, timestampMs }),
        ).finish();
        const out = new Uint8Array(4 + body.length);
        const view = new DataView(out.buffer);
        view.setUint32(0, body.length, false);
        out.set(body, 4);
        return out;
    }

    static decodeEnvelope(body: Uint8Array): {
        msgId?: number;
        payload?: Uint8Array;
        timestampMs?: number;
    } {
        return Proto.Envelope.decode(body) as {
            msgId?: number;
            payload?: Uint8Array;
            timestampMs?: number;
        };
    }

    static tryDecode(buffer: Uint8Array): { packets: Uint8Array[]; rest: Uint8Array } {
        const packets: Uint8Array[] = [];
        let offset = 0;
        while (buffer.length - offset >= 4) {
            const view = new DataView(buffer.buffer, buffer.byteOffset + offset, buffer.length - offset);
            const bodyLen = view.getUint32(0, false);
            if (bodyLen > MAX_PACKET) {
                break;
            }
            if (buffer.length - offset < 4 + bodyLen) {
                break;
            }
            packets.push(buffer.subarray(offset + 4, offset + 4 + bodyLen));
            offset += 4 + bodyLen;
        }
        return { packets, rest: buffer.subarray(offset) };
    }
}
