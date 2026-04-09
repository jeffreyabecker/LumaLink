import { describe, expect, it, vi } from 'vitest';

let currentApi: {
    getSystemStatus: ReturnType<typeof vi.fn>;
    setSystemState: ReturnType<typeof vi.fn>;
} | null = null;

vi.mock('@src/api', () => ({
    createApi: vi.fn(async () => {
        if (!currentApi)
        {
            throw new Error('API mock not configured');
        }

        return currentApi;
    }),
}));

function createStorage()
{
    const values = new Map<string, string>();
    return {
        get length()
        {
            return values.size;
        },
        getItem(key: string)
        {
            return values.get(key) ?? null;
        },
        clear()
        {
            values.clear();
        },
        key(index: number)
        {
            return [...values.keys()][index] ?? null;
        },
        setItem(key: string, value: string)
        {
            values.set(key, value);
        },
        removeItem(key: string)
        {
            values.delete(key);
        },
    } satisfies Storage;
}

async function flushMicrotasks()
{
    await Promise.resolve();
    await Promise.resolve();
}

describe('useGlobalLight', () => {
    it('hydrates from the API when the composable is called', async () => {
        const api = {
            getSystemStatus: vi.fn(async () => ({
                power: true,
                brightness: 144,
                maxBrightness: 255,
                lifecycleState: 'running',
                ready: true,
                degraded: false,
                millisecondsPerTick: 25,
                degradedReasons: [],
            })),
            setSystemState: vi.fn(),
        };
        currentApi = api;

        vi.stubGlobal('sessionStorage', createStorage());

        const { resetGlobalLightStateForTests, useGlobalLight } = await import('./useGlobalLight');
        resetGlobalLightStateForTests();
        const globalLight = useGlobalLight();
        await globalLight.ensureHydrated();

        expect(api.getSystemStatus).toHaveBeenCalledTimes(1);
        expect(globalLight.power.value).toBe('on');
        expect(globalLight.brightness.value).toBe(144);
        expect(globalLight.lastSource.value).toBe('live');
        expect(globalLight.powerControlEnabled.value).toBe(false);
    });

    it('round-trips brightness mutations through the system-state endpoint', async () => {
        const snapshots = [
            {
                power: false,
                brightness: 0,
                maxBrightness: 255,
                lifecycleState: 'running',
                ready: true,
                degraded: false,
                millisecondsPerTick: 25,
                degradedReasons: [],
            },
            {
                power: true,
                brightness: 200,
                maxBrightness: 255,
                lifecycleState: 'running',
                ready: true,
                degraded: false,
                millisecondsPerTick: 25,
                degradedReasons: [],
            },
        ];
        const api = {
            getSystemStatus: vi.fn(async () => snapshots.shift() ?? snapshots[0]),
            setSystemState: vi.fn(async () => ({
                outcome: 'updated',
                stateVersion: 2,
                previousStateVersion: 1,
            })),
        };
        currentApi = api;

        vi.stubGlobal('sessionStorage', createStorage());

        const { resetGlobalLightStateForTests, useGlobalLight } = await import('./useGlobalLight');
        resetGlobalLightStateForTests();
        const globalLight = useGlobalLight();
        await globalLight.ensureHydrated();
        await globalLight.setBrightness(200);

        expect(api.setSystemState).toHaveBeenCalledWith({ action: 'brightness', brightness: 200 });
        expect(api.getSystemStatus).toHaveBeenCalledTimes(2);
        expect(globalLight.power.value).toBe('on');
        expect(globalLight.brightness.value).toBe(200);
    });

    it('reports power control as unsupported when asked to toggle power', async () => {
        const api = {
            getSystemStatus: vi.fn(async () => ({
                power: true,
                brightness: 120,
                maxBrightness: 255,
                lifecycleState: 'running',
                ready: true,
                degraded: false,
                millisecondsPerTick: 25,
                degradedReasons: [],
            })),
            setSystemState: vi.fn(),
        };
        currentApi = api;

        vi.stubGlobal('sessionStorage', createStorage());

        const { resetGlobalLightStateForTests, useGlobalLight } = await import('./useGlobalLight');
        resetGlobalLightStateForTests();
        const globalLight = useGlobalLight();
        await globalLight.ensureHydrated();

        await expect(globalLight.setPower('off')).rejects.toThrow('System power mutation is not exposed');
        expect(api.setSystemState).not.toHaveBeenCalled();
    });

    it('falls back to the session cache when the live fetch fails', async () => {
        vi.useFakeTimers();
        vi.setSystemTime(new Date('2026-04-05T12:00:00Z'));

        const storage = createStorage();
        storage.setItem('lumalink:shell:global-light:v1', JSON.stringify({
            snapshot: {
                schemaVersion: 1,
                stateVersion: 8,
                power: 'on',
                brightness: 88,
                brightnessRange: { min: 0, max: 255 },
            },
            expiresAt: Date.now() + 30_000,
        }));

        const api = {
            getSystemStatus: vi.fn(async () => {
                throw new Error('offline');
            }),
            setSystemState: vi.fn(),
        };
        currentApi = api;

        vi.stubGlobal('sessionStorage', storage);

        const { resetGlobalLightStateForTests, useGlobalLight } = await import('./useGlobalLight');
        resetGlobalLightStateForTests();
        const globalLight = useGlobalLight();
        await globalLight.ensureHydrated();

        expect(globalLight.power.value).toBe('on');
        expect(globalLight.brightness.value).toBe(88);
        expect(globalLight.lastSource.value).toBe('cache');

        vi.useRealTimers();
    });
});