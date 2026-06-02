import {
    parseRenderStreamSnapshot,
    type RenderStreamSnapshotBatch,
} from './SegmentSnapshot';

export interface RenderStreamSocket
{
    binaryType: BinaryType;
    readyState: number;
    OPEN?: number;
    onopen: ((event: Event) => void) | null;
    onclose: ((event: CloseEvent) => void) | null;
    onerror: ((event: Event) => void) | null;
    onmessage: ((event: MessageEvent) => void) | null;
    close: () => void;
}

export interface RenderStreamConnectionOptions
{
    url?: string;
    reconnectDelayMs?: number;
    debug?: boolean;
    createSocket?: (url: string) => RenderStreamSocket;
}

function arraysEqual(left: Uint8Array, right: Uint8Array)
{
    if (left.byteLength !== right.byteLength)
    {
        return false;
    }

    for (let index = 0; index < left.byteLength; index += 1)
    {
        if (left[index] !== right[index])
        {
            return false;
        }
    }

    return true;
}

async function readBinaryMessage(data: unknown)
{
    if (data instanceof ArrayBuffer)
    {
        return new Uint8Array(data);
    }

    if (data instanceof Uint8Array)
    {
        return data;
    }

    if (typeof Blob !== 'undefined' && data instanceof Blob)
    {
        return new Uint8Array(await data.arrayBuffer());
    }

    return null;
}

function defaultCreateSocket(url: string)
{
    return new WebSocket(url) as RenderStreamSocket;
}

export class RenderStreamConnection
{
    private url: string;
    private reconnectDelayMs: number;
    private createSocket: (url: string) => RenderStreamSocket;
    private debug: boolean;

    private socket: RenderStreamSocket | null = null;
    private reconnectTimer: ReturnType<typeof setTimeout> | null = null;
    private manualDisconnect = false;
    // payloads are passed directly to processing — no stored pendingPayload

    private readonly openReadyState = 1;
    private readonly closedReadyState = 3;

    // Event callbacks
    public onConnected?: () => void;
    public onDisconnected?: () => void;
    public onSnapshotBatchReceived?: (batch: RenderStreamSnapshotBatch) => void;

    constructor(options: RenderStreamConnectionOptions = {})
    {
        this.url = options.url ?? 'ws://localhost:6402/api/ws/render-state';
        this.reconnectDelayMs = options.reconnectDelayMs ?? 1000;
        this.createSocket = options.createSocket ?? defaultCreateSocket;
        this.debug = options.debug ?? false;
    }

    private dbg(...args: unknown[])
    {
        if (!this.debug) { return; }
        // eslint-disable-next-line no-console
        console.debug('[RenderStreamConnection]', ...args);
    }

    private clearReconnectTimer()
    {
        if (this.reconnectTimer !== null)
        {
            clearTimeout(this.reconnectTimer);
            this.reconnectTimer = null;
        }
    }

    private scheduleReconnect()
    {
        this.clearReconnectTimer();
        this.reconnectTimer = setTimeout(() => {
            this.reconnectTimer = null;
            if (!this.manualDisconnect)
            {
                this.connect();
            }
        }, this.reconnectDelayMs);
    }


    private processPayload(payload: Uint8Array)
    {
        const snapshotBatch = parseRenderStreamSnapshot(payload);
        if (snapshotBatch === null)
        {
            this.dbg('failed to parse snapshot batch');
            return;
        }

        this.dbg('received snapshot batch', { sequence: snapshotBatch.sequence });

        if (this.onSnapshotBatchReceived)
        {
            try {
                this.onSnapshotBatchReceived(snapshotBatch);
            }
            catch (err) {
                this.dbg('onSnapshotBatchReceived handler threw', err);
            }
        }
    }

    // Scheduling removed — we process payloads immediately when received

    private async handleMessage(event: MessageEvent)
    {
        const payload = await readBinaryMessage(event.data);
        if (payload === null)
        {
            return;
        }

        this.dbg('received message', { byteLength: payload.byteLength });

        // Directly process incoming payload
        this.processPayload(payload);
    }

    private attachSocket(nextSocket: RenderStreamSocket)
    {
        nextSocket.binaryType = 'arraybuffer';
        nextSocket.onopen = () => {
            this.dbg('socket opened', { url: this.url });
            if (this.onConnected)
            {
                try { this.onConnected(); } catch (err) { this.dbg('onConnected handler threw', err); }
            }
        };
        nextSocket.onmessage = (event) => {
            this.dbg('socket onmessage');
            void this.handleMessage(event);
        };
        nextSocket.onerror = () => {
            const connected = nextSocket.readyState === (nextSocket.OPEN ?? this.openReadyState);
            this.dbg('socket error', { readyState: nextSocket.readyState, connected });
        };
        nextSocket.onclose = () => {
            this.dbg('socket closed');
            if (this.socket === nextSocket)
            {
                this.socket = null;
            }

            if (this.onDisconnected)
            {
                try { this.onDisconnected(); } catch (err) { this.dbg('onDisconnected handler threw', err); }
            }

            if (!this.manualDisconnect)
            {
                this.scheduleReconnect();
            }
        };

        // Some runtimes can complete the handshake before listeners are attached.
        if (nextSocket.readyState === (nextSocket.OPEN ?? this.openReadyState))
        {
            if (this.onConnected)
            {
                try { this.onConnected(); } catch (err) { this.dbg('onConnected handler threw', err); }
            }
        }
    }

    public connect()
    {
        if (this.socket && this.socket.readyState !== this.closedReadyState)
        {
            return;
        }

        this.manualDisconnect = false;
        this.clearReconnectTimer();

        this.dbg('connecting', { url: this.url });
        this.socket = this.createSocket(this.url);
        this.attachSocket(this.socket);
    }

    public disconnect(permanent = true)
    {
        this.manualDisconnect = permanent;
        this.clearReconnectTimer();


        this.dbg('disconnect', { permanent });

        const activeSocket = this.socket;
        this.socket = null;
        if (activeSocket)
        {
            activeSocket.onopen = null;
            activeSocket.onmessage = null;
            activeSocket.onerror = null;
            activeSocket.onclose = null;
            activeSocket.close();
        }
    }

    public reconnect()
    {
        this.disconnect(false);
        this.connect();
    }
}

export default RenderStreamConnection;
