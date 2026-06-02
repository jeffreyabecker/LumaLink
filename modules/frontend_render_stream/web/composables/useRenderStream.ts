import { getCurrentScope, onScopeDispose, ref, type Ref } from 'vue';

import {
    parseRenderStreamSnapshot,
    type RenderStreamSnapshot,
    type RenderStreamSnapshotBatch,
    type SegmentSnapshot as RenderStreamSegment,
} from './SegmentSnapshot';

export { parseRenderStreamSnapshot } from './SegmentSnapshot';
export type { RenderStreamSnapshot, RenderStreamSnapshotBatch, SegmentSnapshot as RenderStreamSegment } from './SegmentSnapshot';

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

function segmentsEqual(leftSegment: RenderStreamSegment, rightSegment: RenderStreamSegment)
{
    if (leftSegment.segmentKey !== rightSegment.segmentKey ||
        leftSegment.enabled !== rightSegment.enabled ||
        leftSegment.sequence !== rightSegment.sequence)
    {
        return false;
    }

    return arraysEqual(leftSegment.pixels, rightSegment.pixels);
}

function mergeSegmentMaps(current: Map<string, RenderStreamSegment>, incoming: Map<string, RenderStreamSegment>)
{
    if (current.size !== incoming.size)
    {
        return incoming;
    }

    let changed = false;
    const merged = new Map<string, RenderStreamSegment>();

    for (const [segmentKey, incomingSegment] of incoming)
    {
        const currentSegment = current.get(segmentKey);
        if (!currentSegment)
        {
            return incoming;
        }

        if (segmentsEqual(currentSegment, incomingSegment))
        {
            merged.set(segmentKey, currentSegment);
            continue;
        }

        changed = true;
        merged.set(segmentKey, incomingSegment);
    }

    return changed ? merged : current;
}

function resolveRenderStreamUrl()
{
    return 'ws://localhost:6402/api/ws/render-state';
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
    const debug = options.debug ?? false;
    const logPrefix = '[useRenderStream]';
    function dbg(...args: unknown[]) {
        if (!debug) { return; }
        // eslint-disable-next-line no-console
        console.debug(logPrefix, ...args);
    }

    const connected = ref(false);
    const sequence = ref<number | null>(null);
    const segments = ref<Map<string, RenderStreamSegment>>(new Map<string, RenderStreamSegment>());

    const reconnectDelayMs = options.reconnectDelayMs ?? 1000;
    const createSocket = options.createSocket ?? defaultCreateSocket;
    const socketUrl = options.url ?? resolveRenderStreamUrl();
    const openReadyState = 1;
    const closedReadyState = 3;

    let socket: RenderStreamSocket | null = null;
    let reconnectTimer: ReturnType<typeof setTimeout> | null = null;
    let manualDisconnect = false;
    let processFrame: number | null = null;
    let pendingPayload: Uint8Array | null = null;
    let lastProcessedPayload: Uint8Array | null = null;

    function clearReconnectTimer()
    {
        if (reconnectTimer !== null)
        {
            clearTimeout(reconnectTimer);
            reconnectTimer = null;
        }
    }

    function cancelScheduledProcessing()
    {
        if (processFrame === null)
        {
            return;
        }

        if (typeof window !== 'undefined' && typeof window.cancelAnimationFrame === 'function')
        {
            window.cancelAnimationFrame(processFrame);
        }
        else
        {
            clearTimeout(processFrame);
        }

        processFrame = null;
    }

    function flushPendingPayload()
    {
        processFrame = null;

        const payload = pendingPayload;
        pendingPayload = null;
        if (payload === null)
        {
            return;
        }

        if (lastProcessedPayload !== null && arraysEqual(lastProcessedPayload, payload))
        {
            dbg('skipping identical payload to lastProcessedPayload');
            return;
        }

        const snapshotBatch = parseRenderStreamSnapshot(payload);
        if (snapshotBatch === null)
        {
            dbg('failed to parse snapshot batch');
            return;
        }

        const snapshot = snapshotBatch.snapshots[snapshotBatch.snapshots.length - 1] ?? null;
        if (snapshot === null)
        {
            dbg('snapshot batch contained no snapshots');
            return;
        }

        lastProcessedPayload = payload;

        sequence.value = snapshotBatch.sequence;
        dbg('processing snapshot', { sequence: snapshotBatch.sequence, incomingSegments: snapshot.segments.size, currentSegments: segments.value.size });

        const mergedSegments = mergeSegmentMaps(segments.value, snapshot.segments);
        if (mergedSegments !== segments.value)
        {
            dbg('segments changed; updating segments', { previous: segments.value.size, next: mergedSegments.size });
            segments.value = mergedSegments;
        }
    }

    function schedulePayloadProcessing()
    {
        if (processFrame !== null)
        {
            return;
        }

        if (typeof window !== 'undefined' && typeof window.requestAnimationFrame === 'function')
        {
            processFrame = window.requestAnimationFrame(() => {
                flushPendingPayload();
            });
            return;
        }

        processFrame = setTimeout(() => {
            flushPendingPayload();
        }, 0) as unknown as number;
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

        dbg('received message', { byteLength: payload.byteLength });

        if (pendingPayload !== null && arraysEqual(pendingPayload, payload))
        {
            return;
        }

        if (lastProcessedPayload !== null && arraysEqual(lastProcessedPayload, payload))
        {
            return;
        }

        pendingPayload = payload;
        schedulePayloadProcessing();
    }

    function attachSocket(nextSocket: RenderStreamSocket)
    {
        nextSocket.binaryType = 'arraybuffer';
        nextSocket.onopen = () => {
            connected.value = true;
            dbg('socket opened', { url: socketUrl });
        };
        nextSocket.onmessage = (event) => {
            connected.value = true;
            dbg('socket onmessage');
            void handleMessage(event);
        };
        nextSocket.onerror = () => {
            connected.value = nextSocket.readyState === (nextSocket.OPEN ?? openReadyState);
            dbg('socket error', { readyState: nextSocket.readyState });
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

        dbg('connecting', { url: socketUrl });
        socket = createSocket(socketUrl);
        attachSocket(socket);
    }

    function disconnect(permanent = true)
    {
        manualDisconnect = permanent;
        clearReconnectTimer();
        cancelScheduledProcessing();
        pendingPayload = null;
        connected.value = false;

        dbg('disconnect', { permanent });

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
        segments: segments as Readonly<Ref<Map<string, RenderStreamSegment>>>,
        connect,
        disconnect,
        reconnect,
    };
}