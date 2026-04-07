import { getCurrentScope, onScopeDispose, ref, type Ref } from 'vue';

import { decode } from '@src/vendor/msgpack';

export interface RenderStreamSegment
{
    segmentKey: string;
    outputKeys: string[];
    enabled: boolean;
    renderMode: string;
    nextEligibleFrameIndex: number;
    pixels: Uint8Array;
}

export interface RenderStreamSnapshot
{
    type: string;
    sequence: number;
    segments: Array<RenderStreamSegment>;
}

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

export interface UseRenderStreamOptions
{
    url?: string;
    reconnectDelayMs?: number;
    createSocket?: (url: string) => RenderStreamSocket;
}

function isRecord(value: unknown): value is Record<string, unknown>
{
    return value !== null && typeof value === 'object' && !Array.isArray(value);
}

function toNumber(value: unknown)
{
    const parsed = typeof value === 'number' ? value : Number(value);
    return Number.isFinite(parsed) ? parsed : null;
}

function toUint8Array(value: unknown)
{
    if (value instanceof Uint8Array)
    {
        return value;
    }

    if (value instanceof ArrayBuffer)
    {
        return new Uint8Array(value);
    }

    if (Array.isArray(value) && value.every((entry) => typeof entry === 'number'))
    {
        return Uint8Array.from(value);
    }

    return null;
}

function normalizeSegment(value: unknown): RenderStreamSegment | null
{
    if (!isRecord(value))
    {
        return null;
    }

    const segmentKey = typeof value.segmentKey === 'string' ? value.segmentKey : null;
    const enabled = typeof value.enabled === 'boolean' ? value.enabled : true;
    const renderMode = typeof value.renderMode === 'string' ? value.renderMode : 'effect';
    const nextEligibleFrameIndex = toNumber(value.nextEligibleFrameIndex);
    const pixels = toUint8Array(value.pixels);
    if (!segmentKey || nextEligibleFrameIndex === null || pixels === null)
    {
        return null;
    }

    const outputKeys = Array.isArray(value.outputKeys)
        ? value.outputKeys.filter((entry): entry is string => typeof entry === 'string')
        : [];

    return {
        segmentKey,
        outputKeys,
        enabled,
        renderMode,
        nextEligibleFrameIndex,
        pixels,
    };
}

export function parseRenderStreamSnapshot(payload: Uint8Array): RenderStreamSnapshot | null
{
    const decoded = decode(payload);
    if (!isRecord(decoded))
    {
        return null;
    }

    const type = typeof decoded.type === 'string' ? decoded.type : null;
    const sequence = toNumber(decoded.sequence);
    if (type !== 'render.snapshot' || sequence === null)
    {
        return null;
    }

    const segments = Array.isArray(decoded.segments)
        ? decoded.segments.map((segment) => normalizeSegment(segment)).filter((segment): segment is RenderStreamSegment => segment !== null)
        : [];

    return {
        type,
        sequence,
        segments,
    };
}

function resolveRenderStreamUrl()
{
    if (typeof window === 'undefined' || typeof window.location === 'undefined')
    {
        return 'ws://localhost/api/ws/render-state';
    }

    const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
    return `${protocol}//${window.location.host}/api/ws/render-state`;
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

export function useRenderStream(options: UseRenderStreamOptions = {})
{
    const connected = ref(false);
    const sequence = ref<number | null>(null);
    const segments = ref<Array<RenderStreamSegment>>([]);

    const reconnectDelayMs = options.reconnectDelayMs ?? 1000;
    const createSocket = options.createSocket ?? defaultCreateSocket;
    const socketUrl = options.url ?? resolveRenderStreamUrl();
    const openReadyState = 1;
    const closedReadyState = 3;

    let socket: RenderStreamSocket | null = null;
    let reconnectTimer: ReturnType<typeof setTimeout> | null = null;
    let manualDisconnect = false;

    function clearReconnectTimer()
    {
        if (reconnectTimer !== null)
        {
            clearTimeout(reconnectTimer);
            reconnectTimer = null;
        }
    }

    function scheduleReconnect()
    {
        clearReconnectTimer();
        reconnectTimer = setTimeout(() => {
            reconnectTimer = null;
            if (!manualDisconnect)
            {
                connect();
            }
        }, reconnectDelayMs);
    }

    async function handleMessage(event: MessageEvent)
    {
        const payload = await readBinaryMessage(event.data);
        if (payload === null)
        {
            return;
        }

        const snapshot = parseRenderStreamSnapshot(payload);
        if (snapshot === null)
        {
            return;
        }

        sequence.value = snapshot.sequence;
        segments.value = snapshot.segments;
    }

    function attachSocket(nextSocket: RenderStreamSocket)
    {
        nextSocket.binaryType = 'arraybuffer';
        nextSocket.onopen = () => {
            connected.value = true;
        };
        nextSocket.onmessage = (event) => {
            connected.value = true;
            void handleMessage(event);
        };
        nextSocket.onerror = () => {
            connected.value = nextSocket.readyState === (nextSocket.OPEN ?? openReadyState);
        };
        nextSocket.onclose = () => {
            connected.value = false;
            if (socket === nextSocket)
            {
                socket = null;
            }

            if (!manualDisconnect)
            {
                scheduleReconnect();
            }
        };

        // Some runtimes can complete the handshake before listeners are attached.
        if (nextSocket.readyState === (nextSocket.OPEN ?? openReadyState))
        {
            connected.value = true;
        }
    }

    function connect()
    {
        if (socket && socket.readyState !== closedReadyState)
        {
            return;
        }

        manualDisconnect = false;
        clearReconnectTimer();

        socket = createSocket(socketUrl);
        attachSocket(socket);
    }

    function disconnect(permanent = true)
    {
        manualDisconnect = permanent;
        clearReconnectTimer();
        connected.value = false;

        const activeSocket = socket;
        socket = null;
        if (activeSocket)
        {
            activeSocket.onopen = null;
            activeSocket.onmessage = null;
            activeSocket.onerror = null;
            activeSocket.onclose = null;
            activeSocket.close();
        }
    }

    function reconnect()
    {
        disconnect(false);
        connect();
    }

    connect();

    if (getCurrentScope())
    {
        onScopeDispose(() => {
            disconnect();
        });
    }

    return {
        connected: connected as Readonly<Ref<boolean>>,
        sequence: sequence as Readonly<Ref<number | null>>,
        segments: segments as Readonly<Ref<Array<RenderStreamSegment>>>,
        connect,
        disconnect,
        reconnect,
    };
}