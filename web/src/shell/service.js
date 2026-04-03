import { createApi } from '../api/index.js';
import { readOverview } from './overview.js';
import {
  applyState,
  createState,
  enqueueNotification,
  formatBrightnessPercent,
  resolveRuntimeHealth,
} from './state.js';

function createNotification(level, message)
{
  return { level, message };
}

function shouldHydrate(context)
{
  return typeof fetch === 'function' && /^https?:$/.test(context.windowRef?.location?.protocol ?? '');
}

async function getApi()
{
  return createApi();
}

async function readRuntimeStatus(api)
{
  return api.getSystemRuntimeStatus();
}

async function readGlobalLight(api)
{
  return api.getSystemGlobalLight();
}

async function setGlobalPower(api, nextPower)
{
  return api.setSystemGlobalLightPower({ state: nextPower });
}

async function setGlobalBrightness(api, brightness)
{
  return api.setSystemGlobalBrightness({ brightness });
}

export async function hydrateChrome(context)
{
  if (!shouldHydrate(context))
  {
    return context.store?.state ?? context.state ?? createState();
  }

  const overview = await readOverview();
  const runtimeStatus = overview.runtimeStatus;
  const globalLight = overview.globalLight;
  const runtimeHealth = resolveRuntimeHealth(runtimeStatus);
  const nextState = {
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
  };

  applyState(context, nextState);
  bindStatusRefresh(context);

  for (const notification of overview.notifications)
  {
    enqueueNotification(context, createNotification(notification.level, notification.message));
  }

  return context.store?.state ?? context.state;
}

async function refreshGlobalLightState(context)
{
  try
  {
    const api = await getApi();
    const [runtimeStatus, globalLight] = await Promise.all([
      readRuntimeStatus(api),
      readGlobalLight(api),
    ]);
    const runtimeHealth = resolveRuntimeHealth(runtimeStatus);
    applyState(context, {
      connectionLabel: 'Connected',
      connectionTone: 'success',
      runtimeLabel: runtimeHealth.label,
      runtimeTone: runtimeHealth.tone,
      power: globalLight?.power ?? 'unknown',
      brightness: globalLight?.brightness ?? 0,
      brightnessMin: globalLight?.brightnessRange?.min ?? 0,
      brightnessMax: globalLight?.brightnessRange?.max ?? 255,
      brightnessEnabled: !!globalLight,
      freshnessLevel: 'fresh',
      freshnessSummary: 'Shell state live',
    });
  }
  catch
  {
    applyState(context, {
      connectionLabel: 'Stale',
      connectionTone: 'warning',
      overrideVisible: true,
      overrideTone: 'warning',
      overrideSummary: 'Shell state may be stale',
      freshnessLevel: 'stale',
      freshnessSummary: 'Shell state may be stale',
    });
    enqueueNotification(context, createNotification('warning', 'Shell status refresh failed; showing stale state.'));
  }
}

function bindStatusRefresh(context)
{
  if (context.refreshTimerId || !context.windowRef?.setInterval)
  {
    return;
  }

  const intervalMs = Math.max(5000, Number(context.store?.state?.refreshIntervalMs ?? context.state?.refreshIntervalMs ?? 15000));
  context.refreshTimerId = context.windowRef.setInterval(() => {
    refreshGlobalLightState(context).catch(() => {
      // Refresh failures are reflected in shell state and notifications.
    });
  }, intervalMs);
}

async function submitGlobalPowerToggle(context, closeFrame)
{
  const currentPower = context.store?.state?.power ?? context.state?.power;
  const nextPower = currentPower === 'on' ? 'off' : 'on';
  try
  {
    const api = await getApi();
    await setGlobalPower(api, nextPower);
    enqueueNotification(context, createNotification('success', `Global power set ${nextPower}.`));
    await refreshGlobalLightState(context);
    closeFrame(context, 'closed');
  }
  catch
  {
    enqueueNotification(context, createNotification('error', 'Global power update failed.'));
  }
}

export function bindChromeEnhancement(context, closeFrame)
{
  if (context.shellRoot.getAttribute('data-shell-chrome-bound') === 'true')
  {
    return;
  }

  context.shellRoot.setAttribute('data-shell-chrome-bound', 'true');
  applyState(context, createState());

  const controlHandlers = {
    onPowerToggle: async () => {
      await submitGlobalPowerToggle(context, closeFrame);
    },
    onBrightnessCommit: async (brightness, max) => {
      try
      {
        const api = await getApi();
        await setGlobalBrightness(api, brightness);
        enqueueNotification(context, createNotification('success', `Brightness set to ${formatBrightnessPercent(brightness, max)}.`));
        await refreshGlobalLightState(context);
      }
      catch
      {
        enqueueNotification(context, createNotification('error', 'Brightness update failed.'));
      }
    },
  };

  context.globalLightControls?.bindHandlers(controlHandlers);
  context.compactDock?.bindGlobalLightHandlers(controlHandlers);
}