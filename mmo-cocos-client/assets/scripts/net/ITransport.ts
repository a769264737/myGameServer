export interface ITransport {
    readonly name: string;
    connect(host: string, port: number): boolean;
    disconnect(): void;
    isConnected(): boolean;
    send(packet: Uint8Array): boolean;
    /** Raw protobuf Envelope bodies (length prefix already stripped). */
    poll(): Uint8Array[];
}
