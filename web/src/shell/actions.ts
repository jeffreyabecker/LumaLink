import type { ShellChromeApi } from './chrome';
import { fetchChromeState, sendBrightness, sendPowerToggle } from './chrome';
import { getState, setState, type ShellNotification, type ShellState } from './state';

export interface ShellActionEnvironment
{
    api: ShellChromeApi;
    windowRef?: Window | null;
    storage?: Storage | null;
}

let refreshTimerId: ReturnType<typeof globalThis.setInterval> | null = null;
let refreshTimerIntervalMs: number | null = null;

function resolveWindowRef(app: ShellActionEnvironment): Window | null
{
    if (app.windowRef)
    {
        return app.windowRef;
    }

    return typeof window === 'undefined' ? null : window;
}

function resolveStorage(app: ShellActionEnvironment): Storage | null
{
    if (app.storage)
    {
        return app.storage;
    }

    const windowRef = resolveWindowRef(app);
    if (!windowRef)
    {
        return null;
    }

    try
    {
        return windowRef.sessionStorage;
    }
    catch
    {
        return null;
    }
}

function shouldHydrate(app: ShellActionEnvironment): boolean
{
    const protocol = resolveWindowRef(app)?.location?.protocol ?? '';
    return /^https?:$/.test(protocol);
}

function formatBrightnessPercent(brightness: number, max: number): string
{
    if (!Number.isFinite(brightness) || !Number.isFinite(max) || max <= 0)
    {
        return '0%';
    }

    return `${Math.round((brightness / max) * 100)}%`;
}

function appendNotification(level: ShellNotification['level'], message: string): void
{
    const notifications = [...getState().notifications, { level, message }].slice(-4);
    setState({ notifications });
}

function syncRefreshTimer(app: ShellActionEnvironment, intervalMs: number): void
{
    const windowRef = resolveWindowRef(app);
    if (!windowRef)
    {
        return;
    }

    if (refreshTimerId != null && refreshTimerIntervalMs === intervalMs)
    {
        return;
    }

    stopChromeRefreshPolling(app);
    refreshTimerIntervalMs = intervalMs;
    refreshTimerId = windowRef.setInterval(() => {
        void refreshChrome(app);
    }, intervalMs);
}

function createStalePatch(state: ShellState)
{
    return {
        connectionLabel: 'Stale',
        connectionTone: 'warning',
        overrideVisible: true,
        overrideTone: 'warning',
        overrideSummary: 'Shell state may be stale',
        freshnessLevel: 'stale',
        freshnessSummary: 'Shell state may be stale',
        refreshStrategy: state.refreshStrategy,
        refreshIntervalMs: state.refreshIntervalMs,
        staleAfterMs: state.staleAfterMs,
    } as const;
}

export function stopChromeRefreshPolling(app?: ShellActionEnvironment): void
{
    const windowRef = app ? resolveWindowRef(app) : (typeof window === 'undefined' ? null : window);

    if (refreshTimerId != null && windowRef)
    {
        windowRef.clearInterval(refreshTimerId);
    }

    refreshTimerId = null;
    refreshTimerIntervalMs = null;
}

export async function hydrateChrome(app: ShellActionEnvironment): Promise<ShellState>
{
    if (!shouldHydrate(app))
    {
        return getState();
    }

    const patch = await fetchChromeState(app.api, {
        storage: resolveStorage(app),
        state: getState(),
    });

    const nextState = setState(patch);
    syncRefreshTimer(app, Math.max(5000, Number(nextState.refreshIntervalMs || 15000)));
    return nextState;
}

export async function refreshChrome(app: ShellActionEnvironment): Promise<ShellState>
{
    if (!shouldHydrate(app))
    {
        return getState();
    }

    try
    {
        const patch = await fetchChromeState(app.api, {
            storage: resolveStorage(app),
            state: getState(),
        });

        const nextState = setState(patch);
        syncRefreshTimer(app, Math.max(5000, Number(nextState.refreshIntervalMs || 15000)));
        return nextState;
    }
    catch
    {
        const nextState = setState(createStalePatch(getState()));
        appendNotification('warning', 'Shell status refresh failed; showing stale state.');
        return nextState;
    }
}

export async function toggleGlobalPower(app: ShellActionEnvironment): Promise<ShellState>
{
    const state = getState();
    const nextPower = state.power === 'on' ? 'off' : 'on';

    try
    {
        const patch = await sendPowerToggle(app.api, nextPower, {
            storage: resolveStorage(app),
            state,
        });

        const nextState = setState({
            ...patch,
            frameMode: 'closed',
        });

        appendNotification('success', `Global power set ${nextPower}.`);
        return nextState;
    }
    catch
    {
        appendNotification('error', 'Global power update failed.');
        return getState();
    }
}

export async function commitBrightness(app: ShellActionEnvironment, brightness: number, max = 255): Promise<ShellState>
{
    try
    {
        const patch = await sendBrightness(app.api, brightness, {
            storage: resolveStorage(app),
            state: getState(),
        });

        const nextState = setState(patch);
        appendNotification('success', `Brightness set to ${formatBrightnessPercent(brightness, max)}.`);
        return nextState;
    }
    catch
    {
        appendNotification('error', 'Brightness update failed.');
        return getState();
    }
}