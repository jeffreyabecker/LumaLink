import { createApi } from '../api/index.js';
import {
  createOverview,
  readCachedGlobalLight,
  writeCachedGlobalLight,
} from './overview.js';
import {
  createState,
  formatBrightnessPercent,
  resolveRuntimeHealth,
} from './state.js';

export function normalizeFrameMode(mode)
{
  return ['closed', 'nav', 'brightness', 'status'].includes(mode) ? mode : 'closed';
}

function patchState(state, patch)
{
  return { ...state, ...(patch ?? {}) };
}

export function createInitialState(context = {})
{
  return {
    ...createState(),
    frameMode: 'closed',
    navPendingPageId: '',
    breakpoint: 'desktop',
    shellArea: context.shellArea ?? 'unknown',
    phoneNavPlacement: context.phoneNavPlacement ?? 'none',
    statusDensity: 'full',
  };
}

function createNotification(level, message)
{
  return { level, message };
}

function appendNotification(state, notification)
{
  return [...(state.notifications ?? []), notification].slice(-4);
}

function shouldHydrate(context)
{
  return typeof fetch === 'function' && /^https?:$/.test(context.windowRef?.location?.protocol ?? '');
}

function resolveStorage(context)
{
  return context.windowRef?.sessionStorage ?? globalThis.sessionStorage;
}

async function getApi(context)
{
  context.shellApiPromise ??= createApi();
  return context.shellApiPromise;
}

async function readRuntimeStatus(context)
{
  const api = await getApi(context);
  return api.getSystemRuntimeStatus();
}

async function readGlobalLight(context)
{
  const api = await getApi(context);
  return api.getSystemGlobalLight();
}

async function setGlobalPower(context, nextPower)
{
  const api = await getApi(context);
  return api.setSystemGlobalLightPower({ state: nextPower });
}

async function setGlobalBrightness(context, brightness)
{
  const api = await getApi(context);
  return api.setSystemGlobalBrightness({ brightness });
}

function buildChromePatchFromOverview(overview)
{
  const runtimeStatus = overview.runtimeStatus;
  const globalLight = overview.globalLight;
  const runtimeHealth = resolveRuntimeHealth(runtimeStatus);

  return {
    connectionLabel: runtimeStatus || globalLight ? 'Connected' : 'Unavailable',
    connectionTone: runtimeStatus || globalLight ? 'success' : 'danger',
    runtimeLabel: runtimeHealth.label,
    runtimeTone: runtimeHealth.tone,
    power: globalLight?.power ?? 'unknown',
    brightness: globalLight?.brightness ?? 0,
    brightnessMin: globalLight?.brightnessRange?.min ?? 0,
    brightnessMax: globalLight?.brightnessRange?.max ?? 255,
    brightnessEnabled: !!globalLight,
    overrideVisible: overview.diagnostics.active,
    overrideTone: overview.diagnostics.tone,
    overrideSummary: overview.diagnostics.summary,
    freshnessLevel: overview.freshness?.level ?? (overview.partial ? 'stale' : 'fresh'),
    freshnessSummary: overview.freshness?.summary ?? (overview.partial ? 'Shell state may be stale' : 'Shell state live'),
    refreshStrategy: overview.freshness?.strategy ?? 'polling',
    refreshIntervalMs: overview.freshness?.pollIntervalMs ?? 15000,
    staleAfterMs: overview.freshness?.staleAfterMs ?? 30000,
    notifications: overview.notifications ?? [],
  };
}

async function readOverviewSnapshot(context, state)
{
  const storage = resolveStorage(context);
  const cachedGlobalLight = readCachedGlobalLight(storage);
  const [runtimeResult, globalLightResult] = await Promise.allSettled([
    readRuntimeStatus(context),
    readGlobalLight(context),
  ]);

  const liveGlobalLight = globalLightResult.status === 'fulfilled' ? globalLightResult.value : null;
  const effectiveGlobalLight = liveGlobalLight ?? cachedGlobalLight ?? {
    power: state.power,
    brightness: state.brightness,
    brightnessRange: {
      min: state.brightnessMin,
      max: state.brightnessMax,
    },
  };

  if (liveGlobalLight)
  {
    writeCachedGlobalLight(liveGlobalLight, storage);
  }

  return createOverview({
    runtimeStatus: runtimeResult.status === 'fulfilled' ? runtimeResult.value : null,
    runtimeError: runtimeResult.status === 'rejected' ? runtimeResult.reason : null,
    globalLight: effectiveGlobalLight,
    globalLightError: globalLightResult.status === 'rejected' ? globalLightResult.reason : null,
  });
}

function syncPollingTimer(context, intervalMs)
{
  if (!context.pollingManager)
  {
    return;
  }

  context.pollingManager.sync(intervalMs, () => {
    context.store.dispatch('refreshChrome').catch(() => {
      // Refresh failures are reduced into store state by the action itself.
    });
  });
}

function buildFailureState(state, notification)
{
  return patchState(state, {
    connectionLabel: 'Stale',
    connectionTone: 'warning',
    overrideVisible: true,
    overrideTone: 'warning',
    overrideSummary: 'Shell state may be stale',
    freshnessLevel: 'stale',
    freshnessSummary: 'Shell state may be stale',
    notifications: appendNotification(state, notification),
  });
}

export function createActions(context)
{
  return {
    bootstrap(state)
    {
      return state;
    },
    initializeChrome(state)
    {
      return patchState(createState(), {
        frameMode: state.frameMode,
        navPendingPageId: state.navPendingPageId,
        breakpoint: state.breakpoint,
        shellArea: state.shellArea,
        phoneNavPlacement: state.phoneNavPlacement,
        statusDensity: state.statusDensity,
      });
    },
    applyChromeState(state, patch)
    {
      return patchState(state, patch ?? {});
    },
    enqueueNotification(state, notification)
    {
      const notifications = [...(state.notifications ?? []), notification].slice(-4);
      return patchState(state, { notifications });
    },
    setFrameMode(state, frameMode)
    {
      return patchState(state, { frameMode: normalizeFrameMode(frameMode) });
    },
    setNavigationPending(state, nextPageId)
    {
      return patchState(state, { navPendingPageId: nextPageId ?? '' });
    },
    clearNavigationPending(state)
    {
      return patchState(state, { navPendingPageId: '' });
    },
    syncResponsiveState(state, nextState)
    {
      const nextFrameMode = nextState?.frameMode ?? state.frameMode;
      return patchState(state, {
        breakpoint: nextState?.breakpoint ?? state.breakpoint,
        shellArea: nextState?.shellArea ?? state.shellArea,
        phoneNavPlacement: nextState?.phoneNavPlacement ?? state.phoneNavPlacement,
        statusDensity: nextState?.statusDensity ?? state.statusDensity,
        frameMode: normalizeFrameMode(nextFrameMode),
      });
    },
    async hydrateChrome(state)
    {
      if (!shouldHydrate(context))
      {
        return state;
      }

      const nextState = patchState(state, buildChromePatchFromOverview(await readOverviewSnapshot(context, state)));
      syncPollingTimer(context, Math.max(5000, Number(nextState.refreshIntervalMs ?? 15000)));
      return nextState;
    },
    async refreshChrome(state)
    {
      if (!shouldHydrate(context))
      {
        return state;
      }

      try
      {
        const nextState = patchState(state, buildChromePatchFromOverview(await readOverviewSnapshot(context, state)));
        syncPollingTimer(context, Math.max(5000, Number(nextState.refreshIntervalMs ?? 15000)));
        return nextState;
      }
      catch
      {
        return buildFailureState(state, createNotification('warning', 'Shell status refresh failed; showing stale state.'));
      }
    },
    hydrationFailed(state)
    {
      return buildFailureState(state, createNotification('error', 'Shell hydration failed.'));
    },
    async toggleGlobalPower(state)
    {
      const currentPower = state.power;
      const nextPower = currentPower === 'on' ? 'off' : 'on';
      if (nextPower !== 'on' && nextPower !== 'off')
      {
        return state;
      }

      try
      {
        await setGlobalPower(context, nextPower);
        const refreshedState = patchState(state, buildChromePatchFromOverview(await readOverviewSnapshot(context, state)));
        return patchState(refreshedState, {
          frameMode: 'closed',
          notifications: appendNotification(refreshedState, createNotification('success', `Global power set ${nextPower}.`)),
        });
      }
      catch
      {
        return patchState(state, {
          notifications: appendNotification(state, createNotification('error', 'Global power update failed.')),
        });
      }
    },
    async commitBrightness(state, payload)
    {
      try
      {
        await setGlobalBrightness(context, payload?.brightness ?? 0);
        const refreshedState = patchState(state, buildChromePatchFromOverview(await readOverviewSnapshot(context, state)));
        return patchState(refreshedState, {
          notifications: appendNotification(
            refreshedState,
            createNotification('success', `Brightness set to ${formatBrightnessPercent(payload?.brightness ?? 0, payload?.max ?? 255)}.`)
          ),
        });
      }
      catch
      {
        return patchState(state, {
          notifications: appendNotification(state, createNotification('error', 'Brightness update failed.')),
        });
      }
    },
  };
}

export const renderActions = Object.freeze([
  'bootstrap',
  'initializeChrome',
  'applyChromeState',
  'enqueueNotification',
  'setFrameMode',
  'setNavigationPending',
  'clearNavigationPending',
  'syncResponsiveState',
  'hydrateChrome',
  'refreshChrome',
  'hydrationFailed',
  'toggleGlobalPower',
  'commitBrightness',
]);