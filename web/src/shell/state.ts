export type ShellTone = 'success' | 'warning' | 'danger' | 'loading';
export type ShellStatusLevel = 'loading' | 'healthy' | 'warning' | 'critical';
export type ShellFreshnessLevel = 'fresh' | 'stale';
export type ShellFrameMode = 'closed' | 'nav' | 'brightness' | 'status';
export type ShellBreakpoint = 'desktop' | 'tablet' | 'phone';
export type ShellPowerState = 'on' | 'off' | 'unknown';

export interface ShellNotification
{
    level: 'success' | 'warning' | 'error';
    message: string;
}

export interface ShellState
{
    connectionLabel: string;
    connectionTone: ShellTone;
    runtimeLabel: string;
    runtimeTone: ShellTone;
    power: ShellPowerState;
    brightness: number;
    brightnessMin: number;
    brightnessMax: number;
    brightnessEnabled: boolean;
    statusLevel: ShellStatusLevel;
    statusSummary: string;
    overrideVisible: boolean;
    overrideTone: ShellTone;
    overrideSummary: string;
    freshnessLevel: ShellFreshnessLevel;
    freshnessSummary: string;
    refreshStrategy: 'polling';
    refreshIntervalMs: number;
    staleAfterMs: number;
    notifications: ShellNotification[];
    frameMode: ShellFrameMode;
    navPendingPageId: string;
    breakpoint: ShellBreakpoint;
    shellArea: string;
    phoneNavPlacement: string;
    statusDensity: 'full' | 'compact';
}

export type ShellStatePatch = Partial<ShellState>;
export type ShellRenderCallback = (state: ShellState) => void;

const defaultState: ShellState = {
    connectionLabel: 'Connecting',
    connectionTone: 'loading',
    runtimeLabel: 'Waiting for runtime',
    runtimeTone: 'loading',
    power: 'unknown',
    brightness: 0,
    brightnessMin: 0,
    brightnessMax: 255,
    brightnessEnabled: false,
    statusLevel: 'loading',
    statusSummary: 'Connecting',
    overrideVisible: false,
    overrideTone: 'success',
    overrideSummary: 'Local control active',
    freshnessLevel: 'fresh',
    freshnessSummary: 'Shell state live',
    refreshStrategy: 'polling',
    refreshIntervalMs: 15000,
    staleAfterMs: 30000,
    notifications: [],
    frameMode: 'closed',
    navPendingPageId: '',
    breakpoint: 'desktop',
    shellArea: 'unknown',
    phoneNavPlacement: 'none',
    statusDensity: 'full',
};

let shellState: ShellState = createInitialShellState();
let renderCallback: ShellRenderCallback | null = null;

export function createInitialShellState(overrides: ShellStatePatch = {}): ShellState
{
    return {
        ...defaultState,
        ...overrides,
        notifications: Array.isArray(overrides.notifications)
            ? [...overrides.notifications]
            : [...defaultState.notifications],
    };
}

export function getState(): ShellState
{
    return shellState;
}

export function setState(patch: ShellStatePatch): ShellState
{
    Object.assign(shellState, patch);
    renderCallback?.(shellState);
    return shellState;
}

export function replaceState(nextState: ShellState): ShellState
{
    shellState = {
        ...nextState,
        notifications: [...nextState.notifications],
    };
    renderCallback?.(shellState);
    return shellState;
}

export function resetState(overrides: ShellStatePatch = {}): ShellState
{
    shellState = createInitialShellState(overrides);
    renderCallback?.(shellState);
    return shellState;
}

export function registerRenderCallback(callback: ShellRenderCallback | null): () => void
{
    renderCallback = callback;

    return () => {
        if (renderCallback === callback)
        {
            renderCallback = null;
        }
    };
}