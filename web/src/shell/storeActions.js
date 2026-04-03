import {
  formatBrightnessPercent,
  resolveRuntimeHealth,
} from './selectors.js';
import { createShellState, normalizeFrameMode } from './storeModel.js';

function patchState(state, patch)
{
  return { ...state, ...(patch ?? {}) };
}

function createNotification(level, message)
{
  return { level, message };
}

function appendNotification(state, notification)
{
  return [...(state.notifications ?? []), notification].slice(-4);
}

function shouldHydrate(app)
{
  return typeof fetch === 'function' && /^https?:$/.test(app.windowRef?.location?.protocol ?? '');
}

function buildChromePatchFromSnapshot(snapshot)
{
  const runtimeStatus = snapshot.runtimeStatus;
  const globalLight = snapshot.globalLight;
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
    overrideVisible: snapshot.diagnostics.active,
    overrideTone: snapshot.diagnostics.tone,
    overrideSummary: snapshot.diagnostics.summary,
    freshnessLevel: snapshot.freshness?.level ?? (snapshot.partial ? 'stale' : 'fresh'),
    freshnessSummary: snapshot.freshness?.summary ?? (snapshot.partial ? 'Shell state may be stale' : 'Shell state live'),
    refreshStrategy: snapshot.freshness?.strategy ?? 'polling',
    refreshIntervalMs: snapshot.freshness?.pollIntervalMs ?? 15000,
    staleAfterMs: snapshot.freshness?.staleAfterMs ?? 30000,
    notifications: snapshot.notifications ?? [],
  };
}

async function readChromeSnapshot(app, state)
{
  const chromeService = await app.getChromeService();
  return chromeService.readChromeSnapshot(state);
}

function syncPollingTimer(app, intervalMs)
{
  if (!app.pollingManager)
  {
    return;
  }

  app.pollingManager.sync(intervalMs, () => {
    app.dispatch('refreshChrome').catch(() => {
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

export function createShellStoreActions(app)
{
  return {
    bootstrap(state)
    {
      return state;
    },
    initializeChrome(state)
    {
      return patchState(createShellState(), {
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
      if (!shouldHydrate(app))
      {
        return state;
      }

      const nextState = patchState(state, buildChromePatchFromSnapshot(await readChromeSnapshot(app, state)));
      syncPollingTimer(app, Math.max(5000, Number(nextState.refreshIntervalMs ?? 15000)));
      return nextState;
    },
    async refreshChrome(state)
    {
      if (!shouldHydrate(app))
      {
        return state;
      }

      try
      {
        const nextState = patchState(state, buildChromePatchFromSnapshot(await readChromeSnapshot(app, state)));
        syncPollingTimer(app, Math.max(5000, Number(nextState.refreshIntervalMs ?? 15000)));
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
        const chromeService = await app.getChromeService();
        const refreshedState = patchState(state, buildChromePatchFromSnapshot(await chromeService.setGlobalPower(nextPower, state)));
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
        const chromeService = await app.getChromeService();
        const refreshedState = patchState(
          state,
          buildChromePatchFromSnapshot(await chromeService.setGlobalBrightness(payload?.brightness ?? 0, state))
        );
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