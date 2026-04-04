import type {
    ApiClient,
    GlobalLightSnapshot,
    RuntimeStatusResponse,
} from '../api';

import type { ShellState, ShellStatePatch, ShellTone } from './state';

export type ShellChromeApi = Pick<
    ApiClient,
    'getSystemRuntimeStatus' | 'getSystemGlobalLight' | 'setSystemGlobalLightPower' | 'setSystemGlobalBrightness'
>;

interface ChromeReadOptions
{
    storage?: Storage | null;
    state?: Partial<ShellState> | null;
}

interface CacheRecord
{
    snapshot: GlobalLightSnapshot;
    expiresAt: number;
}

const GlobalLightCacheKey = 'picoled:shell:global-light:v1';
const GlobalLightCacheTtlMs = 30000;
const DefaultRefreshIntervalMs = 15000;
const DefaultStaleAfterMs = 30000;

function getCurrentTime(): number
{
    return Date.now();
}

function readCachedGlobalLight(storage: Storage | null | undefined): GlobalLightSnapshot | null
{
    if (!storage)
    {
        return null;
    }

    try
    {
        const rawValue = storage.getItem(GlobalLightCacheKey);
        if (!rawValue)
        {
            return null;
        }

        const parsed = JSON.parse(rawValue) as Partial<CacheRecord> | null;
        if (!parsed || typeof parsed !== 'object')
        {
            return null;
        }

        if (!Number.isInteger(parsed.expiresAt) || parsed.expiresAt <= getCurrentTime())
        {
            storage.removeItem(GlobalLightCacheKey);
            return null;
        }

        return parsed.snapshot as GlobalLightSnapshot;
    }
    catch
    {
        return null;
    }
}

function writeCachedGlobalLight(storage: Storage | null | undefined, snapshot: GlobalLightSnapshot | null): void
{
    if (!storage || !snapshot)
    {
        return;
    }

    try
    {
        storage.setItem(GlobalLightCacheKey, JSON.stringify({
            snapshot,
            expiresAt: getCurrentTime() + GlobalLightCacheTtlMs,
        } satisfies CacheRecord));
    }
    catch
    {
        // Ignore browser storage failures and continue with live state only.
    }
}

function createFallbackGlobalLight(state: Partial<ShellState> | null | undefined): GlobalLightSnapshot | null
{
    if (!state)
    {
        return null;
    }

    if (state.power !== 'on' && state.power !== 'off')
    {
        return null;
    }

    return {
        schemaVersion: 1,
        stateVersion: 0,
        power: state.power,
        brightness: Number.isFinite(state.brightness) ? Number(state.brightness) : 0,
        brightnessRange: {
            min: Number.isFinite(state.brightnessMin) ? Number(state.brightnessMin) : 0,
            max: Number.isFinite(state.brightnessMax) ? Number(state.brightnessMax) : 255,
        },
    };
}

function resolveRuntimeTone(runtimeStatus: RuntimeStatusResponse | null): ShellTone
{
    if (!runtimeStatus)
    {
        return 'loading';
    }

    if (runtimeStatus.degraded)
    {
        return 'warning';
    }

    if (String(runtimeStatus.lifecycleState || '').toLowerCase().includes('fault'))
    {
        return 'danger';
    }

    return runtimeStatus.ready ? 'success' : 'loading';
}

function resolveRuntimeLabel(runtimeStatus: RuntimeStatusResponse | null): string
{
    if (!runtimeStatus)
    {
        return 'Waiting for runtime';
    }

    if (runtimeStatus.degraded)
    {
        return 'Runtime degraded';
    }

    if (String(runtimeStatus.lifecycleState || '').toLowerCase().includes('fault'))
    {
        return 'Runtime faulted';
    }

    return runtimeStatus.ready ? 'Runtime ready' : 'Runtime starting';
}

function resolveDiagnostics(args: {
    runtimeStatus: RuntimeStatusResponse | null;
    runtimeError: unknown;
    globalLight: GlobalLightSnapshot | null;
    globalLightError: unknown;
}): { active: boolean; tone: ShellTone; summary: string }
{
    const degradedReasons = Array.isArray(args.runtimeStatus?.degradedReasons)
        ? args.runtimeStatus.degradedReasons.filter((reason) => typeof reason === 'string' && reason.length > 0)
        : [];

    if (args.runtimeStatus?.degraded)
    {
        return {
            active: true,
            tone: 'warning',
            summary: degradedReasons.join(' ') || 'Runtime degraded',
        };
    }

    if (args.runtimeError && args.globalLightError)
    {
        return {
            active: true,
            tone: 'danger',
            summary: 'Shell control unavailable',
        };
    }

    if (args.runtimeError)
    {
        return {
            active: true,
            tone: 'warning',
            summary: 'Runtime status unavailable',
        };
    }

    if (args.globalLightError)
    {
        return {
            active: true,
            tone: 'warning',
            summary: 'Global controls unavailable',
        };
    }

    return {
        active: false,
        tone: 'success',
        summary: 'Local control active',
    };
}

function createChromePatch(args: {
    runtimeStatus: RuntimeStatusResponse | null;
    runtimeError: unknown;
    globalLight: GlobalLightSnapshot | null;
    globalLightError: unknown;
}): ShellStatePatch
{
    const diagnostics = resolveDiagnostics(args);
    const partial = Boolean(args.runtimeError || args.globalLightError);

    return {
        connectionLabel: args.runtimeStatus || args.globalLight ? 'Connected' : 'Unavailable',
        connectionTone: args.runtimeStatus || args.globalLight ? 'success' : 'danger',
        runtimeLabel: resolveRuntimeLabel(args.runtimeStatus),
        runtimeTone: resolveRuntimeTone(args.runtimeStatus),
        power: args.globalLight?.power ?? 'unknown',
        brightness: args.globalLight?.brightness ?? 0,
        brightnessMin: args.globalLight?.brightnessRange?.min ?? 0,
        brightnessMax: args.globalLight?.brightnessRange?.max ?? 255,
        brightnessEnabled: Boolean(args.globalLight),
        overrideVisible: diagnostics.active,
        overrideTone: diagnostics.tone,
        overrideSummary: diagnostics.summary,
        freshnessLevel: partial ? 'stale' : 'fresh',
        freshnessSummary: partial ? 'Shell state may be stale' : 'Shell state live',
        refreshStrategy: 'polling',
        refreshIntervalMs: DefaultRefreshIntervalMs,
        staleAfterMs: DefaultStaleAfterMs,
    };
}

export async function fetchChromeState(api: ShellChromeApi, options: ChromeReadOptions = {}): Promise<ShellStatePatch>
{
    const cachedGlobalLight = readCachedGlobalLight(options.storage);
    const [runtimeResult, globalLightResult] = await Promise.allSettled([
        api.getSystemRuntimeStatus(),
        api.getSystemGlobalLight(),
    ]);

    const liveGlobalLight = globalLightResult.status === 'fulfilled' ? globalLightResult.value : null;
    const effectiveGlobalLight = liveGlobalLight
        ?? cachedGlobalLight
        ?? createFallbackGlobalLight(options.state);

    writeCachedGlobalLight(options.storage, liveGlobalLight);

    return createChromePatch({
        runtimeStatus: runtimeResult.status === 'fulfilled' ? runtimeResult.value : null,
        runtimeError: runtimeResult.status === 'rejected' ? runtimeResult.reason : null,
        globalLight: effectiveGlobalLight,
        globalLightError: globalLightResult.status === 'rejected' ? globalLightResult.reason : null,
    });
}

export async function sendPowerToggle(
    api: ShellChromeApi,
    nextPower: 'on' | 'off',
    options: ChromeReadOptions = {},
): Promise<ShellStatePatch>
{
    const [runtimeResult, globalLightResult] = await Promise.allSettled([
        api.getSystemRuntimeStatus(),
        api.setSystemGlobalLightPower({ state: nextPower }),
    ]);

    const globalLight = globalLightResult.status === 'fulfilled'
        ? globalLightResult.value
        : readCachedGlobalLight(options.storage) ?? createFallbackGlobalLight(options.state);

    if (globalLightResult.status === 'fulfilled')
    {
        writeCachedGlobalLight(options.storage, globalLightResult.value);
    }

    return createChromePatch({
        runtimeStatus: runtimeResult.status === 'fulfilled' ? runtimeResult.value : null,
        runtimeError: runtimeResult.status === 'rejected' ? runtimeResult.reason : null,
        globalLight,
        globalLightError: globalLightResult.status === 'rejected' ? globalLightResult.reason : null,
    });
}

export async function sendBrightness(
    api: ShellChromeApi,
    brightness: number,
    options: ChromeReadOptions = {},
): Promise<ShellStatePatch>
{
    const [runtimeResult, globalLightResult] = await Promise.allSettled([
        api.getSystemRuntimeStatus(),
        api.setSystemGlobalBrightness({ brightness }),
    ]);

    const globalLight = globalLightResult.status === 'fulfilled'
        ? globalLightResult.value
        : readCachedGlobalLight(options.storage) ?? createFallbackGlobalLight(options.state);

    if (globalLightResult.status === 'fulfilled')
    {
        writeCachedGlobalLight(options.storage, globalLightResult.value);
    }

    return createChromePatch({
        runtimeStatus: runtimeResult.status === 'fulfilled' ? runtimeResult.value : null,
        runtimeError: runtimeResult.status === 'rejected' ? runtimeResult.reason : null,
        globalLight,
        globalLightError: globalLightResult.status === 'rejected' ? globalLightResult.reason : null,
    });
}