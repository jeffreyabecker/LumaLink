import { computed, effectScope, onScopeDispose, readonly, ref, type EffectScope } from 'vue';

import { createApi, type ApiClient } from '@src/api';
import type { GetSystemStatusResponse } from '@src/api/generated-client';
import { router } from '@src/router';

import { useBreakpoint, type ShellBreakpoint } from './useBreakpoint';
import { useGlobalLight } from './useGlobalLight';
import { useNotifications } from './useNotifications';

export type ShellTone = 'success' | 'warning' | 'danger' | 'loading';
export type ShellStatusLevel = 'loading' | 'healthy' | 'warning' | 'critical';
export type ShellFreshnessLevel = 'fresh' | 'stale';
export type ShellFrameMode = 'closed' | 'nav' | 'brightness' | 'status';
export type ShellStatusDensity = 'full' | 'compact';

interface ShellStateComposable
{
    breakpoint: Readonly<{ value: ShellBreakpoint }>;
    isPhone: Readonly<{ value: boolean }>;
    isTablet: Readonly<{ value: boolean }>;
    isDesktop: Readonly<{ value: boolean }>;
    connectionLabel: Readonly<{ value: string }>;
    connectionTone: Readonly<{ value: ShellTone }>;
    runtimeLabel: Readonly<{ value: string }>;
    runtimeTone: Readonly<{ value: ShellTone }>;
    runtimeLifecycleState: Readonly<{ value: string }>;
    statusLevel: Readonly<{ value: ShellStatusLevel }>;
    statusSummary: Readonly<{ value: string }>;
    statusDensity: Readonly<{ value: ShellStatusDensity }>;
    freshnessLevel: Readonly<{ value: ShellFreshnessLevel }>;
    freshnessSummary: Readonly<{ value: string }>;
    overrideVisible: Readonly<{ value: boolean }>;
    overrideTone: Readonly<{ value: ShellTone }>;
    overrideSummary: Readonly<{ value: string }>;
    frameMode: Readonly<{ value: ShellFrameMode }>;
    shellArea: Readonly<{ value: string }>;
    currentPage: Readonly<{ value: string }>;
    navRoot: Readonly<{ value: string }>;
    power: ReturnType<typeof useGlobalLight>['power'];
    brightness: ReturnType<typeof useGlobalLight>['brightness'];
    brightnessRange: ReturnType<typeof useGlobalLight>['brightnessRange'];
    brightnessEnabled: ReturnType<typeof useGlobalLight>['brightnessEnabled'];
    powerControlEnabled: ReturnType<typeof useGlobalLight>['powerControlEnabled'];
    globalLightLoading: ReturnType<typeof useGlobalLight>['loading'];
    notifications: ReturnType<typeof useNotifications>['notifications'];
    refresh: () => Promise<void>;
    refreshRuntime: () => Promise<GetSystemStatusResponse>;
    setPower: (state: 'on' | 'off') => Promise<void>;
    setBrightness: (brightness: number) => Promise<void>;
    setFrameMode: (nextFrameMode: ShellFrameMode) => void;
    closeFrame: () => void;
    toggleFrameMode: (nextFrameMode: Exclude<ShellFrameMode, 'closed'>) => void;
    notify: ReturnType<typeof useNotifications>['notify'];
    dismissNotification: ReturnType<typeof useNotifications>['dismiss'];
}

const PollIntervalMs = 15_000;
const StaleAfterMs = 30_000;
const FreshnessTickMs = 1_000;

let apiPromise: Promise<ApiClient> | null = null;
let consumerCount = 0;
let shellStateScope: EffectScope | null = null;
let shellStateSingleton: ShellStateComposable | null = null;

function getApiClient()
{
    apiPromise = apiPromise ?? createApi();
    return apiPromise;
}

function deriveShellArea(currentPageId: string)
{
    if (!currentPageId)
    {
        return 'unknown';
    }

    const [shellArea] = currentPageId.split('.');
    return shellArea || 'unknown';
}

function readRouteMetaString(key: string, fallback = '')
{
    const currentRoute = router.currentRoute.value;
    const rawValue = currentRoute.matched.length > 0 || Object.keys(currentRoute.meta).length > 0
        ? currentRoute.meta[key]
        : router.resolve(globalThis.location?.pathname ?? '/').meta[key];

    return typeof rawValue === 'string' ? rawValue : fallback;
}

function formatBrightnessPercent(brightness: number, max: number)
{
    if (!Number.isFinite(brightness) || !Number.isFinite(max) || max <= 0)
    {
        return '0%';
    }

    return `${Math.round((brightness / max) * 100)}%`;
}

function createShellStateSingleton()
{
    shellStateScope = effectScope(true);
    shellStateSingleton = shellStateScope.run(() => {
        const frameMode = ref<ShellFrameMode>('closed');
        const runtimeStatus = ref<GetSystemStatusResponse | null>(null);
        const runtimeLoading = ref(false);
        const runtimeError = ref<unknown>(null);
        const lastSuccessfulRefreshAt = ref<number | null>(null);
        const lastRefreshHadFailure = ref(false);
        const freshnessClock = ref(Date.now());
        const currentPage = computed(() => readRouteMetaString('pageId', 'home'));
        const navRoot = computed(() => readRouteMetaString('navRoot', 'root.home'));
        const globalLight = useGlobalLight({ autoHydrate: false });
        const notifications = useNotifications();
        const breakpoint = useBreakpoint({
            onAutoClose: () => {
                frameMode.value = 'closed';
            },
        });

        let pollTimer: ReturnType<typeof globalThis.setInterval> | null = null;
        let freshnessTimer: ReturnType<typeof globalThis.setInterval> | null = null;

        async function refreshRuntime()
        {
            runtimeLoading.value = true;

            try
            {
                const api = await getApiClient();
                const nextRuntimeStatus = await api.getSystemStatus();
                runtimeStatus.value = nextRuntimeStatus;
                runtimeError.value = null;
                return nextRuntimeStatus;
            }
            catch (error)
            {
                runtimeError.value = error;
                throw error;
            }
            finally
            {
                runtimeLoading.value = false;
            }
        }

        async function refresh()
        {
            let runtimeSucceeded = false;
            let globalLightSucceeded = false;

            try
            {
                await refreshRuntime();
                runtimeSucceeded = true;
            }
            catch
            {
                runtimeSucceeded = false;
            }

            try
            {
                await globalLight.refresh();
                globalLightSucceeded = globalLight.lastSource.value === 'live';
            }
            catch
            {
                globalLightSucceeded = false;
            }

            lastRefreshHadFailure.value = !(runtimeSucceeded && globalLightSucceeded);

            if (!lastRefreshHadFailure.value)
            {
                lastSuccessfulRefreshAt.value = Date.now();
            }
        }

        async function setPower(nextPowerState: 'on' | 'off')
        {
            await globalLight.setPower(nextPowerState);

            try
            {
                await refreshRuntime();
                lastSuccessfulRefreshAt.value = Date.now();
                lastRefreshHadFailure.value = false;
            }
            catch
            {
                lastRefreshHadFailure.value = true;
                throw runtimeError.value;
            }
        }

        async function setBrightness(nextBrightness: number)
        {
            await globalLight.setBrightness(nextBrightness);

            try
            {
                await refreshRuntime();
                lastSuccessfulRefreshAt.value = Date.now();
                lastRefreshHadFailure.value = false;
            }
            catch
            {
                lastRefreshHadFailure.value = true;
                throw runtimeError.value;
            }
        }

        function setFrameMode(nextFrameMode: ShellFrameMode)
        {
            frameMode.value = nextFrameMode;
        }

        function closeFrame()
        {
            frameMode.value = 'closed';
        }

        function toggleFrameMode(nextFrameMode: Exclude<ShellFrameMode, 'closed'>)
        {
            frameMode.value = frameMode.value === nextFrameMode ? 'closed' : nextFrameMode;
        }

        function startPolling()
        {
            if (pollTimer === null)
            {
                pollTimer = globalThis.setInterval(() => {
                    void refresh();
                }, PollIntervalMs);
            }

            if (freshnessTimer === null)
            {
                freshnessTimer = globalThis.setInterval(() => {
                    freshnessClock.value = Date.now();
                }, FreshnessTickMs);
            }
        }

        function stopPolling()
        {
            if (pollTimer !== null)
            {
                globalThis.clearInterval(pollTimer);
                pollTimer = null;
            }

            if (freshnessTimer !== null)
            {
                globalThis.clearInterval(freshnessTimer);
                freshnessTimer = null;
            }
        }

        const connectionTone = computed<ShellTone>(() => {
            if (runtimeLoading.value && runtimeStatus.value === null && !globalLight.hydrated.value)
            {
                return 'loading';
            }

            if (runtimeStatus.value !== null || globalLight.power.value !== 'unknown' || globalLight.lastSource.value === 'cache')
            {
                return 'success';
            }

            return 'danger';
        });

        const connectionLabel = computed(() => {
            if (connectionTone.value === 'loading')
            {
                return 'Connecting';
            }

            return connectionTone.value === 'success' ? 'Connected' : 'Unavailable';
        });

        const runtimeTone = computed<ShellTone>(() => {
            if (runtimeStatus.value === null)
            {
                return runtimeLoading.value ? 'loading' : 'danger';
            }

            if (runtimeStatus.value.degraded)
            {
                return 'warning';
            }

            if (runtimeStatus.value.lifecycleState.toLowerCase().includes('fault'))
            {
                return 'danger';
            }

            return runtimeStatus.value.ready ? 'success' : 'loading';
        });

        const runtimeLabel = computed(() => {
            if (runtimeStatus.value === null)
            {
                return runtimeLoading.value ? 'Waiting for runtime' : 'Runtime unavailable';
            }

            if (runtimeStatus.value.degraded)
            {
                return 'Runtime degraded';
            }

            if (runtimeStatus.value.lifecycleState.toLowerCase().includes('fault'))
            {
                return 'Runtime faulted';
            }

            return runtimeStatus.value.ready ? 'Runtime ready' : 'Runtime starting';
        });

        const runtimeLifecycleState = computed(() => runtimeStatus.value?.lifecycleState ?? 'unknown');

        const overrideTone = computed<ShellTone>(() => {
            if (runtimeStatus.value?.degraded)
            {
                return 'warning';
            }

            if (runtimeError.value && globalLight.lastError.value)
            {
                return 'danger';
            }

            if (runtimeError.value || globalLight.lastError.value)
            {
                return 'warning';
            }

            return 'success';
        });

        const overrideVisible = computed(() => {
            return runtimeStatus.value?.degraded || Boolean(runtimeError.value) || Boolean(globalLight.lastError.value);
        });

        const overrideSummary = computed(() => {
            if (runtimeStatus.value?.degraded)
            {
                return runtimeStatus.value.degradedReasons.join(' ') || 'Runtime degraded';
            }

            if (runtimeError.value && globalLight.lastError.value)
            {
                return 'Shell control unavailable';
            }

            if (runtimeError.value)
            {
                return 'Runtime status unavailable';
            }

            if (globalLight.lastError.value)
            {
                return 'Global controls unavailable';
            }

            return 'Local control active';
        });

        const statusLevel = computed<ShellStatusLevel>(() => {
            if (connectionTone.value === 'danger' || runtimeTone.value === 'danger' || overrideTone.value === 'danger')
            {
                return 'critical';
            }

            if (overrideVisible.value || connectionTone.value === 'warning' || runtimeTone.value === 'warning')
            {
                return 'warning';
            }

            if (connectionTone.value === 'loading' || runtimeTone.value === 'loading')
            {
                return 'loading';
            }

            return 'healthy';
        });

        const statusSummary = computed(() => {
            if (statusLevel.value === 'healthy')
            {
                if (globalLight.power.value === 'on')
                {
                    return `Ready · Power on · ${formatBrightnessPercent(globalLight.brightness.value, globalLight.brightnessRange.value.max)}`;
                }

                if (globalLight.power.value === 'off')
                {
                    return `Ready · Power off · ${formatBrightnessPercent(globalLight.brightness.value, globalLight.brightnessRange.value.max)}`;
                }

                return 'Ready';
            }

            return [connectionLabel.value, runtimeLabel.value, overrideSummary.value]
                .filter((value) => value.length > 0)
                .join(' · ');
        });

        const statusDensity = computed<ShellStatusDensity>(() => breakpoint.isPhone.value ? 'compact' : 'full');

        const freshnessLevel = computed<ShellFreshnessLevel>(() => {
            if (lastRefreshHadFailure.value)
            {
                return 'stale';
            }

            if (lastSuccessfulRefreshAt.value === null)
            {
                return 'stale';
            }

            return freshnessClock.value - lastSuccessfulRefreshAt.value > StaleAfterMs ? 'stale' : 'fresh';
        });

        const freshnessSummary = computed(() => freshnessLevel.value === 'fresh'
            ? 'Shell state live'
            : 'Shell state may be stale');

        const shellArea = computed(() => deriveShellArea(currentPage.value));

        startPolling();
        void refresh();

        return {
            breakpoint: readonly(breakpoint.current),
            isPhone: breakpoint.isPhone,
            isTablet: breakpoint.isTablet,
            isDesktop: breakpoint.isDesktop,
            connectionLabel: readonly(connectionLabel),
            connectionTone: readonly(connectionTone),
            runtimeLabel: readonly(runtimeLabel),
            runtimeTone: readonly(runtimeTone),
            runtimeLifecycleState: readonly(runtimeLifecycleState),
            statusLevel: readonly(statusLevel),
            statusSummary: readonly(statusSummary),
            statusDensity: readonly(statusDensity),
            freshnessLevel: readonly(freshnessLevel),
            freshnessSummary: readonly(freshnessSummary),
            overrideVisible: readonly(overrideVisible),
            overrideTone: readonly(overrideTone),
            overrideSummary: readonly(overrideSummary),
            frameMode: readonly(frameMode),
            shellArea: readonly(shellArea),
            currentPage: readonly(currentPage),
            navRoot: readonly(navRoot),
            power: globalLight.power,
            brightness: globalLight.brightness,
            brightnessRange: globalLight.brightnessRange,
            brightnessEnabled: globalLight.brightnessEnabled,
            powerControlEnabled: globalLight.powerControlEnabled,
            globalLightLoading: globalLight.loading,
            notifications: notifications.notifications,
            refresh,
            refreshRuntime,
            setPower,
            setBrightness,
            setFrameMode,
            closeFrame,
            toggleFrameMode,
            notify: notifications.notify,
            dismissNotification: notifications.dismiss,
            __stop: stopPolling,
        } as ShellStateComposable & { __stop: () => void };
    }) ?? null;

    if (!shellStateSingleton || !shellStateScope)
    {
        throw new Error('Failed to initialize shell state.');
    }
}

export function useShellState()
{
    if (shellStateSingleton === null)
    {
        createShellStateSingleton();
    }

    if (shellStateSingleton === null)
    {
        throw new Error('Shell state is unavailable.');
    }

    consumerCount += 1;

    onScopeDispose(() => {
        consumerCount = Math.max(0, consumerCount - 1);
        if (consumerCount === 0)
        {
            (shellStateSingleton as ShellStateComposable & { __stop?: () => void }).__stop?.();
            shellStateScope?.stop();
            shellStateScope = null;
            shellStateSingleton = null;
            apiPromise = null;
        }
    });

    return shellStateSingleton;
}

export function resetShellStateForTests()
{
    consumerCount = 0;
    (shellStateSingleton as ShellStateComposable & { __stop?: () => void })?.__stop?.();
    shellStateScope?.stop();
    shellStateScope = null;
    shellStateSingleton = null;
    apiPromise = null;
}