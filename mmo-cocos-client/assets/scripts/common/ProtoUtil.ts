/** Helpers for protobufjs values in native / browser. */
export function protoU64(value: unknown): number {
    if (value == null) {
        return 0;
    }
    if (typeof value === 'number') {
        return value;
    }
    if (typeof value === 'string') {
        const n = Number(value);
        return Number.isNaN(n) ? 0 : n;
    }
    if (typeof value === 'object') {
        const v = value as { toNumber?: () => number; low?: number; high?: number };
        if (typeof v.toNumber === 'function') {
            return v.toNumber();
        }
        if (typeof v.low === 'number') {
            return (v.high || 0) * 0x100000000 + (v.low >>> 0);
        }
    }
    return Number(value) || 0;
}

export function protoBool(value: unknown): boolean {
    if (value === true || value === 1 || value === 'true' || value === '1') {
        return true;
    }
    if (value === false || value === 0 || value === 'false' || value === '0') {
        return false;
    }
    return Boolean(value);
}
