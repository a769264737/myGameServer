/**
 * Resolve protobuf from pb.js CJS facade (fallback if pb-global IIFE is scoped).
 */
import * as PB from './lib/pb.js';

type PbRuntime = {
    Root: { fromJSON: (json: object) => unknown };
};

function resolvePb(): PbRuntime | null {
    const mod = PB as { default?: PbRuntime } & PbRuntime;
    const candidates = [mod.default, mod as PbRuntime, (PB as unknown as { protobuf?: PbRuntime }).protobuf];
    for (const c of candidates) {
        if (c?.Root?.fromJSON) {
            return c;
        }
    }
    return null;
}

const pb = resolvePb();
if (pb) {
    (globalThis as typeof globalThis & { __MMO_PB__?: PbRuntime }).__MMO_PB__ = pb;
}
