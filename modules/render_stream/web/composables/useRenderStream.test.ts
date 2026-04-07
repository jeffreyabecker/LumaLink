import { afterEach, describe, expect, it, vi } from 'vitest';
import { encode } from '@src/vendor/msgpack';

import { parseRenderStreamSnapshot, useRenderStream, type RenderStreamSocket } from './useRenderStream';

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

describe('parseRenderStreamSnapshot', () => {
    it('parses msgpack snapshots with binary pixel payloads', () => {
        const payload = encode({
            type: 'render.snapshot',
            sequence: 42,
            segments: [
                {
                    segmentKey: 'main',
                    outputKeys: ['out0'],
                    enabled: false,
                    renderMode: 'off',
                    nextEligibleFrameIndex: 128,
                    pixels: Uint8Array.from([1, 2, 3, 4, 5, 6]),
                },
            ],
        });

        const snapshot = parseRenderStreamSnapshot(payload);

        expect(snapshot).not.toBeNull();
        expect(snapshot?.sequence).toBe(42);
        expect(snapshot?.segments[0]?.segmentKey).toBe('main');
        expect(snapshot?.segments[0]?.outputKeys).toEqual(['out0']);
        expect(snapshot?.segments[0]?.enabled).toBe(false);
        expect(snapshot?.segments[0]?.renderMode).toBe('off');
        expect(Array.from(snapshot?.segments[0]?.pixels ?? [])).toEqual([1, 2, 3, 4, 5, 6]);
    });
});

describe('useRenderStream', () => {
    it('connects immediately and updates state from snapshots', async () => {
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

        sockets[0]?.emitMessage(encode({
            type: 'render.snapshot',
            sequence: 7,
            segments: [
                {
                    segmentKey: 'left',
                    outputKeys: ['out0'],
                    enabled: true,
                    renderMode: 'effect',
                    nextEligibleFrameIndex: 9,
                    pixels: Uint8Array.from([9, 8, 7]),
                },
            ],
        }));

        await Promise.resolve();

        expect(store.sequence.value).toBe(7);
        expect(store.segments.value).toHaveLength(1);
        expect(store.segments.value[0]?.segmentKey).toBe('left');
        expect(store.segments.value[0]?.outputKeys).toEqual(['out0']);
        expect(store.segments.value[0]?.enabled).toBe(true);
        expect(store.segments.value[0]?.renderMode).toBe('effect');
        expect(store.segments.value[0]?.pixels.length).toBe(3);

        store.disconnect();
        expect(store.connected.value).toBe(false);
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