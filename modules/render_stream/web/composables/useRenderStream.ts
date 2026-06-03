import { ref, onUnmounted, type Ref } from 'vue';

export interface CapturedSegment
{
    key: string;
    pixelCount: number;
    pixels: string;
}

export interface CapturedFrame
{
    tick: number;
    segments: CapturedSegment[];
}

export interface RenderStreamState
{
    connected: Ref<boolean>;
    reconnecting: Ref<boolean>;
    latestFrame: Ref<CapturedFrame | null>;
    connect: () => void;
    disconnect: () => void;
}

function resolveWebSocketUrl(): string
{
    // Always connect directly to the backend — Vite dev server does not
    // forward WebSocket upgrades, so deriving the URL from window.location
    // would target the proxy (port 5174) instead of the native app (port 6402).
    return 'ws://localhost:6402/ws/render-stream';
}

const InitialBackoffMs = 500;
const MaxBackoffMs = 16000;
const BackoffMultiplier = 2;

export function useRenderStream(): RenderStreamState
{
    const connected = ref(false);
    const reconnecting = ref(false);
    const latestFrame = ref<CapturedFrame | null>(null);

    let ws: WebSocket | null = null;
    let backoffMs = InitialBackoffMs;
    let reconnectTimer: ReturnType<typeof setTimeout> | null = null;
    let userDisconnected = false;

    function parseFrame(data: string): CapturedFrame | null
    {
        try
        {
            const parsed = JSON.parse(data) as CapturedFrame;
            if (typeof parsed.tick !== 'number' || !Array.isArray(parsed.segments))
            {
                return null;
            }

            return parsed;
        }
        catch
        {
            return null;
        }
    }

    function scheduleReconnect(): void
    {
        if (reconnectTimer !== null || userDisconnected)
        {
            return;
        }

        reconnecting.value = true;

        reconnectTimer = setTimeout(() =>
        {
            reconnectTimer = null;
            connectWs();
        }, backoffMs);

        backoffMs = Math.min(backoffMs * BackoffMultiplier, MaxBackoffMs);
    }

    function connectWs(): void
    {
        if (ws !== null)
        {
            return;
        }

        const url = resolveWebSocketUrl();
        ws = new WebSocket(url);

        ws.onopen = () =>
        {
            connected.value = true;
            reconnecting.value = false;
            backoffMs = InitialBackoffMs;
        };

        ws.onmessage = (event: MessageEvent<string>) =>
        {
            const frame = parseFrame(event.data);
            if (frame !== null)
            {
                latestFrame.value = frame;
            }
        };

        ws.onclose = () =>
        {
            connected.value = false;
            ws = null;

            if (!userDisconnected)
            {
                scheduleReconnect();
            }
            else
            {
                reconnecting.value = false;
            }
        };

        ws.onerror = () =>
        {
            // Let onclose handle cleanup — calling close() here would
            // trigger an immediate onclose without backoff.
        };
    }

    function connect(): void
    {
        userDisconnected = false;
        reconnecting.value = false;
        backoffMs = InitialBackoffMs;
        connectWs();
    }

    function disconnect(): void
    {
        userDisconnected = true;
        reconnecting.value = false;

        if (reconnectTimer !== null)
        {
            clearTimeout(reconnectTimer);
            reconnectTimer = null;
        }

        if (ws !== null)
        {
            ws.onclose = null;
            ws.close();
            ws = null;
        }

        connected.value = false;
    }

    onUnmounted(() =>
    {
        disconnect();
    });

    return { connected, reconnecting, latestFrame, connect, disconnect };
}
