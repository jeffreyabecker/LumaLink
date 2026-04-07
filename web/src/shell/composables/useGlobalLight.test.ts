import { describe, expect, it, vi } from 'vitest';

let currentApi: {
    getSystemGlobalLight: ReturnType<typeof vi.fn>;
    setSystemGlobalLightPower: ReturnType<typeof vi.fn>;
    setSystemGlobalBrightness: ReturnType<typeof vi.fn>;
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
            getSystemGlobalLight: vi.fn(async () => ({
                schemaVersion: 1,
                stateVersion: 1,
                power: 'on',
                brightness: 144,
                brightnessRange: { min: 0, max: 255 },
            })),
            setSystemGlobalLightPower: vi.fn(),
            setSystemGlobalBrightness: vi.fn(),
        };
        currentApi = api;

        vi.stubGlobal('sessionStorage', createStorage());

        const { resetGlobalLightStateForTests, useGlobalLight } = await import('./useGlobalLight');
        resetGlobalLightStateForTests();
        const globalLight = useGlobalLight();
        await globalLight.ensureHydrated();

        expect(api.getSystemGlobalLight).toHaveBeenCalledTimes(1);
        expect(globalLight.power.value).toBe('on');
        expect(globalLight.brightness.value).toBe(144);
        expect(globalLight.lastSource.value).toBe('live');
    });

    it('round-trips power mutations and refreshes the live snapshot', async () => {
        const snapshots = [
            {
                schemaVersion: 1,
                stateVersion: 1,
                power: 'off',
                brightness: 0,
                brightnessRange: { min: 0, max: 255 },
            },
            {
                schemaVersion: 1,
                stateVersion: 2,
                power: 'on',
                brightness: 200,
                brightnessRange: { min: 0, max: 255 },
            },
        ];
        const api = {
            getSystemGlobalLight: vi.fn(async () => snapshots.shift() ?? snapshots[0]),
            setSystemGlobalLightPower: vi.fn(async () => ({
                schemaVersion: 1,
                stateVersion: 2,
                power: 'on',
                brightness: 200,
                brightnessRange: { min: 0, max: 255 },
            })),
            setSystemGlobalBrightness: vi.fn(),
        };
        currentApi = api;

        vi.stubGlobal('sessionStorage', createStorage());

        const { resetGlobalLightStateForTests, useGlobalLight } = await import('./useGlobalLight');
        resetGlobalLightStateForTests();
        const globalLight = useGlobalLight();
        await globalLight.ensureHydrated();
        await globalLight.setPower('on');

        expect(api.setSystemGlobalLightPower).toHaveBeenCalledWith({ state: 'on' });
        expect(api.getSystemGlobalLight).toHaveBeenCalledTimes(2);
        expect(globalLight.power.value).toBe('on');
        expect(globalLight.brightness.value).toBe(200);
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
            getSystemGlobalLight: vi.fn(async () => {
                throw new Error('offline');
            }),
            setSystemGlobalLightPower: vi.fn(),
            setSystemGlobalBrightness: vi.fn(),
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