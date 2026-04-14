import { readonly, ref } from 'vue';

import { createApi, type ApiClient } from '@src/api';
import type { GetSystemStatusResponse } from '@src/api/generated-client';

export interface BrightnessRange
{
    min: number;
    max: number;
}

export interface GlobalLightSnapshot
{
    power: 'on' | 'off';
    brightness: number;
    brightnessRange: BrightnessRange;
}

export type GlobalLightPowerState = GlobalLightSnapshot['power'] | 'unknown';
export type GlobalLightSource = 'live' | 'cache' | 'none';

interface CachedGlobalLightRecord
{
    snapshot: GlobalLightSnapshot;
    expiresAt: number;
}

const CacheKey = 'lumalink:shell:global-light:v1';
const CacheTtlMs = 30_000;

const DefaultBrightnessRange: BrightnessRange = {
    min: 0,
    max: 255,
};

const power = ref<GlobalLightPowerState>('unknown');
const brightness = ref(0);
const brightnessRange = ref<BrightnessRange>({ ...DefaultBrightnessRange });
const brightnessEnabled = ref(false);
const powerControlEnabled = ref(false);
const loading = ref(false);
const hydrated = ref(false);
const lastError = ref<unknown>(null);
const lastUpdatedAt = ref<number | null>(null);
const lastSource = ref<GlobalLightSource>('none');

let apiPromise: Promise<ApiClient> | null = null;
let hydrationPromise: Promise<void> | null = null;

function getSessionStorage(): Storage | null
{
    try
    {
        return globalThis.sessionStorage ?? null;
    }
    catch
    {
        return null;
    }
}

function getApiClient()
{
    apiPromise = apiPromise ?? createApi();
    return apiPromise;
}

function applySnapshot(snapshot: GlobalLightSnapshot, source: Exclude<GlobalLightSource, 'none'>)
{
    power.value = snapshot.power;
    brightness.value = snapshot.brightness;
    brightnessRange.value = { ...snapshot.brightnessRange };
    brightnessEnabled.value = true;
    powerControlEnabled.value = false;
    hydrated.value = true;
    lastSource.value = source;
    lastUpdatedAt.value = Date.now();
}

function clearState(source: GlobalLightSource = 'none')
{
    power.value = 'unknown';
    brightness.value = 0;
    brightnessRange.value = { ...DefaultBrightnessRange };
    brightnessEnabled.value = false;
    powerControlEnabled.value = false;
    lastSource.value = source;
}

function normalizeSystemStatus(status: GetSystemStatusResponse): GlobalLightSnapshot
{
    return {
        power: status.power ? 'on' : 'off',
        brightness: status.brightness,
        brightnessRange: {
            min: 0,
            max: Math.max(0, status.maxBrightness),
        },
    };
}

function readCachedSnapshot()
{
    const storage = getSessionStorage();
    if (!storage)
    {
        return null;
    }

    try
    {
        const rawValue = storage.getItem(CacheKey);
        if (!rawValue)
        {
            return null;
        }

        const parsed = JSON.parse(rawValue) as Partial<CachedGlobalLightRecord> | null;
        if (!parsed || typeof parsed !== 'object' || typeof parsed.expiresAt !== 'number')
        {
            storage.removeItem(CacheKey);
            return null;
        }

        if (parsed.expiresAt <= Date.now())
        {
            storage.removeItem(CacheKey);
            return null;
        }

        return parsed.snapshot ?? null;
    }
    catch
    {
        return null;
    }
}

function writeCachedSnapshot(snapshot: GlobalLightSnapshot)
{
    const storage = getSessionStorage();
    if (!storage)
    {
        return;
    }

    try
    {
        storage.setItem(CacheKey, JSON.stringify({
            snapshot,
            expiresAt: Date.now() + CacheTtlMs,
        } satisfies CachedGlobalLightRecord));
    }
    catch
    {
        // Ignore session storage failures and continue with in-memory state.
    }
}

async function fetchLiveSnapshot()
{
    const api = await getApiClient();
    const status = await api.getSystemStatus();
    return normalizeSystemStatus(status);
}

async function refresh()
{
    loading.value = true;

    try
    {
        const snapshot = await fetchLiveSnapshot();
        applySnapshot(snapshot, 'live');
        writeCachedSnapshot(snapshot);
        lastError.value = null;
        return snapshot;
    }
    catch (error)
    {
        lastError.value = error;
        const cachedSnapshot = readCachedSnapshot();
        if (cachedSnapshot)
        {
            applySnapshot(cachedSnapshot, 'cache');
        }
        else
        {
            clearState('none');
        }

        hydrated.value = true;
        throw error;
    }
    finally
    {
        loading.value = false;
    }
}

function ensureHydrated()
{
    if (!hydrated.value && !hydrationPromise)
    {
        hydrationPromise = refresh()
            .catch(() => undefined)
            .finally(() => {
                hydrationPromise = null;
            });
    }

    return hydrationPromise ?? Promise.resolve();
}

async function setPower(_nextPowerState: GlobalLightSnapshot['power'])
{
    const error = new Error('System power mutation is not exposed by the current HTTP API.');
    lastError.value = error;
    throw error;
}

async function setBrightness(nextBrightness: number)
{
    loading.value = true;

    try
    {
        const api = await getApiClient();
        await api.setSystemState({
            action: 'brightness',
            brightness: nextBrightness,
        });
        lastError.value = null;
        return refresh();
    }
    catch (error)
    {
        lastError.value = error;
        throw error;
    }
    finally
    {
        loading.value = false;
    }
}

export function useGlobalLight(options: { autoHydrate?: boolean } = {})
{
    if (options.autoHydrate !== false)
    {
        void ensureHydrated();
    }

    return {
        power: readonly(power),
        brightness: readonly(brightness),
        brightnessRange: readonly(brightnessRange),
        brightnessEnabled: readonly(brightnessEnabled),
        powerControlEnabled: readonly(powerControlEnabled),
        loading: readonly(loading),
        hydrated: readonly(hydrated),
        lastError: readonly(lastError),
        lastUpdatedAt: readonly(lastUpdatedAt),
        lastSource: readonly(lastSource),
        refresh,
        setPower,
        setBrightness,
        ensureHydrated,
    };
}

export function resetGlobalLightStateForTests()
{
    apiPromise = null;
    hydrationPromise = null;
    power.value = 'unknown';
    brightness.value = 0;
    brightnessRange.value = { ...DefaultBrightnessRange };
    brightnessEnabled.value = false;
    powerControlEnabled.value = false;
    loading.value = false;
    hydrated.value = false;
    lastError.value = null;
    lastUpdatedAt.value = null;
    lastSource.value = 'none';
}