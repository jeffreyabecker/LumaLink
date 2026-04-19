import { afterEach, describe, expect, it, vi } from 'vitest';
import { encode } from '@src/vendor/msgpack';

import { parseRenderStreamSnapshot, useRenderStream, type RenderStreamSocket } from './useRenderStream';

function makeRenderSnapshot(sequence: number,
    segments: Record<string, { enabled?: boolean; sequence: number; pixels: number[] }>)
{
    return encode({
        type: 'render.snapshot',
        sequence,
        segments: Object.fromEntries(
            Object.entries(segments).map(([segmentKey, segment]) => [segmentKey, {
                enabled: segment.enabled ?? true,
                sequence: segment.sequence,
                pixels: Uint8Array.from(segment.pixels),
            }]),
        ),
    });
}

class MockWebSocket implements RenderStreamSocket
{
    static readonly CONNECTING = 0;
    static readonly OPEN = 1;
    static readonly CLOSING = 2;
    static readonly CLOSED = 3;

    binaryType: BinaryType = 'blob';
    readyState = MockWebSocket.CONNECTING;
    onopen: ((event: Event) => void) | null = null;
    onclose: ((event: CloseEvent) => void) | null = null;
    onerror: ((event: Event) => void) | null = null;
    onmessage: ((event: MessageEvent) => void) | null = null;

    constructor(public readonly url: string)
    {
    }

    emitOpen()
    {
        this.readyState = MockWebSocket.OPEN;
        this.onopen?.(new Event('open'));
    }

    emitMessage(data: ArrayBuffer | Uint8Array)
    {
        const payload = data instanceof Uint8Array ? data.buffer.slice(data.byteOffset, data.byteOffset + data.byteLength) : data;
        this.onmessage?.(new MessageEvent('message', { data: payload }));
    }

    emitClose()
    {
        this.readyState = MockWebSocket.CLOSED;
        this.onclose?.(new CloseEvent('close'));
    }

    close()
    {
        this.readyState = MockWebSocket.CLOSED;
    }
}

afterEach(() => {
    vi.useRealTimers();
    vi.restoreAllMocks();
});

async function flushScheduledPayloadProcessing()
{
    await Promise.resolve();
    vi.runAllTimers();
    await Promise.resolve();
}

describe('parseRenderStreamSnapshot', () => {
    it('parses msgpack snapshots with binary pixel payloads', () => {
        const payload = makeRenderSnapshot(42, {
            main: {
                enabled: false,
                sequence: 128,
                pixels: [1, 2, 3, 4, 5, 6],
            },
        });

        const snapshot = parseRenderStreamSnapshot(payload);
        const mainSegment = snapshot?.segments.get('main');

        expect(snapshot).not.toBeNull();
        expect(snapshot?.sequence).toBe(42);
        expect(mainSegment?.segmentKey).toBe('main');
        expect(mainSegment?.enabled).toBe(false);
        expect(mainSegment?.sequence).toBe(128);
        expect(Array.from(mainSegment?.pixels ?? [])).toEqual([1, 2, 3, 4, 5, 6]);
    });

    it('returns null for invalid msgpack payloads', () => {
        const snapshot = parseRenderStreamSnapshot(Uint8Array.from([0xc1, 0xc1, 0xc1]));

        expect(snapshot).toBeNull();
    });
});

describe('useRenderStream', () => {
    it('uses the temporary hard-coded localhost websocket URL by default', () => {
        const sockets: Array<MockWebSocket> = [];
        const store = useRenderStream({
            createSocket: (url) => {
                const socket = new MockWebSocket(url);
                sockets.push(socket);
                return socket;
            },
        });

        expect(sockets).toHaveLength(1);
        expect(sockets[0]?.url).toBe('ws://localhost:6402/api/ws/render-state');

        store.disconnect();
    });

    it('connects immediately and updates state from snapshots', async () => {
        vi.useFakeTimers();

        const sockets: Array<MockWebSocket> = [];
        const store = useRenderStream({
            url: 'ws://example.test/api/ws/render-state',
            createSocket: (url) => {
                const socket = new MockWebSocket(url);
                sockets.push(socket);
                return socket;
            },
        });

        expect(sockets).toHaveLength(1);
        expect(sockets[0]?.binaryType).toBe('arraybuffer');

        sockets[0]?.emitOpen();
        expect(store.connected.value).toBe(true);

        sockets[0]?.emitMessage(makeRenderSnapshot(7, {
            left: {
                sequence: 9,
                pixels: [9, 8, 7],
            },
        }));

        await flushScheduledPayloadProcessing();

        expect(store.sequence.value).toBe(7);
        expect(store.segments.value.size).toBe(1);
        expect(store.segments.value.get('left')?.segmentKey).toBe('left');
        expect(store.segments.value.get('left')?.enabled).toBe(true);
        expect(store.segments.value.get('left')?.sequence).toBe(9);
        expect(store.segments.value.get('left')?.pixels.length).toBe(3);

        store.disconnect();
        expect(store.connected.value).toBe(false);
    });

    it('preserves segment state when the incoming payload is identical', async () => {
        vi.useFakeTimers();

        const sockets: Array<MockWebSocket> = [];
        const store = useRenderStream({
            url: 'ws://example.test/api/ws/render-state',
            createSocket: (url) => {
                const socket = new MockWebSocket(url);
                sockets.push(socket);
                return socket;
            },
        });

        sockets[0]?.emitOpen();
        sockets[0]?.emitMessage(makeRenderSnapshot(10, {
            left: {
                sequence: 11,
                pixels: [1, 2, 3, 4],
            },
        }));

        await flushScheduledPayloadProcessing();

        const firstSegmentsReference = store.segments.value;

        sockets[0]?.emitMessage(makeRenderSnapshot(11, {
            left: {
                sequence: 11,
                pixels: [1, 2, 3, 4],
            },
        }));

        await flushScheduledPayloadProcessing();

        expect(store.sequence.value).toBe(11);
        expect(store.segments.value).toBe(firstSegmentsReference);
    });

    it('preserves unchanged segment references when only one segment changes', async () => {
        vi.useFakeTimers();

        const sockets: Array<MockWebSocket> = [];
        const store = useRenderStream({
            url: 'ws://example.test/api/ws/render-state',
            createSocket: (url) => {
                const socket = new MockWebSocket(url);
                sockets.push(socket);
                return socket;
            },
        });

        sockets[0]?.emitOpen();
        sockets[0]?.emitMessage(makeRenderSnapshot(20, {
            left: {
                sequence: 21,
                pixels: [1, 2, 3, 4],
            },
            right: {
                sequence: 21,
                pixels: [5, 6, 7, 8],
            },
        }));

        await flushScheduledPayloadProcessing();

        const firstLeftSegment = store.segments.value.get('left');
        const firstRightSegment = store.segments.value.get('right');

        sockets[0]?.emitMessage(makeRenderSnapshot(21, {
            left: {
                sequence: 21,
                pixels: [1, 2, 3, 4],
            },
            right: {
                sequence: 22,
                pixels: [9, 10, 11, 12],
            },
        }));

        await flushScheduledPayloadProcessing();

        expect(store.segments.value.get('left')).toBe(firstLeftSegment);
        expect(store.segments.value.get('right')).not.toBe(firstRightSegment);
    });

    it('coalesces bursty websocket messages to the latest pending snapshot', async () => {
        vi.useFakeTimers();

        const sockets: Array<MockWebSocket> = [];
        const store = useRenderStream({
            url: 'ws://example.test/api/ws/render-state',
            createSocket: (url) => {
                const socket = new MockWebSocket(url);
                sockets.push(socket);
                return socket;
            },
        });

        sockets[0]?.emitOpen();
        sockets[0]?.emitMessage(makeRenderSnapshot(30, {
            left: {
                sequence: 31,
                pixels: [1, 2, 3, 4],
            },
        }));
        sockets[0]?.emitMessage(makeRenderSnapshot(31, {
            left: {
                sequence: 32,
                pixels: [9, 10, 11, 12],
            },
        }));

        await flushScheduledPayloadProcessing();

        expect(store.sequence.value).toBe(31);
        expect(Array.from(store.segments.value.get('left')?.pixels ?? [])).toEqual([9, 10, 11, 12]);
    });

    it('ignores invalid websocket payloads without changing rendered state', async () => {
        vi.useFakeTimers();

        const sockets: Array<MockWebSocket> = [];
        const store = useRenderStream({
            url: 'ws://example.test/api/ws/render-state',
            createSocket: (url) => {
                const socket = new MockWebSocket(url);
                sockets.push(socket);
                return socket;
            },
        });

        sockets[0]?.emitOpen();
        sockets[0]?.emitMessage(makeRenderSnapshot(40, {
            left: {
                sequence: 41,
                pixels: [1, 2, 3, 4],
            },
        }));

        await flushScheduledPayloadProcessing();

        const previousSegments = store.segments.value;

        sockets[0]?.emitMessage(Uint8Array.from([0xc1, 0xc1, 0xc1]));

        await flushScheduledPayloadProcessing();

        expect(store.sequence.value).toBe(40);
        expect(store.segments.value).toBe(previousSegments);

        sockets[0]?.emitMessage(makeRenderSnapshot(41, {
            left: {
                sequence: 42,
                pixels: [9, 10, 11, 12],
            },
        }));

        await flushScheduledPayloadProcessing();

        expect(store.sequence.value).toBe(41);
        expect(Array.from(store.segments.value.get('left')?.pixels ?? [])).toEqual([9, 10, 11, 12]);
    });

    it('reconnects one second after an unexpected close', () => {
        vi.useFakeTimers();

        const sockets: Array<MockWebSocket> = [];
        useRenderStream({
            url: 'ws://example.test/api/ws/render-state',
            createSocket: (url) => {
                const socket = new MockWebSocket(url);
                sockets.push(socket);
                return socket;
            },
        });

        expect(sockets).toHaveLength(1);
        sockets[0]?.emitClose();

        vi.advanceTimersByTime(999);
        expect(sockets).toHaveLength(1);

        vi.advanceTimersByTime(1);
        expect(sockets).toHaveLength(2);
    });

    it('does not reconnect after a manual disconnect', () => {
        vi.useFakeTimers();

        const sockets: Array<MockWebSocket> = [];
        const store = useRenderStream({
            url: 'ws://example.test/api/ws/render-state',
            createSocket: (url) => {
                const socket = new MockWebSocket(url);
                sockets.push(socket);
                return socket;
            },
        });

        expect(sockets).toHaveLength(1);
        store.disconnect();
        sockets[0]?.emitClose();

        vi.advanceTimersByTime(1000);
        expect(sockets).toHaveLength(1);
    });
});