import { createApi } from './api/index.js';
import { readShellOverview } from './shellOverview.js';
import {
  applyShellChromeState,
  createShellChromeState,
  enqueueShellNotification,
  formatBrightnessPercent,
  resolveRuntimeHealth,
} from './shellChromeState.js';

function createNotification(level, message)
{
  return { level, message };
}

function shouldHydrateShell(context)
{
  return typeof fetch === 'function' && /^https?:$/.test(context.windowRef?.location?.protocol ?? '');
}

async function getShellApi()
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

export async function hydrateShellChrome(context)
{
  if (!shouldHydrateShell(context))
  {
    return context.shellStore?.state ?? context.shellState ?? createShellChromeState();
  }

  const overview = await readShellOverview();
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

  applyShellChromeState(context, nextState);
  bindShellStatusRefresh(context);

  for (const notification of overview.notifications)
  {
    enqueueShellNotification(context, createNotification(notification.level, notification.message));
  }

  return context.shellStore?.state ?? context.shellState;
}

async function refreshGlobalLightState(context)
{
  try
  {
    const api = await getShellApi();
    const [runtimeStatus, globalLight] = await Promise.all([
      readRuntimeStatus(api),
      readGlobalLight(api),
    ]);
    const runtimeHealth = resolveRuntimeHealth(runtimeStatus);
    applyShellChromeState(context, {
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
    applyShellChromeState(context, {
      connectionLabel: 'Stale',
      connectionTone: 'warning',
      overrideVisible: true,
      overrideTone: 'warning',
      overrideSummary: 'Shell state may be stale',
      freshnessLevel: 'stale',
      freshnessSummary: 'Shell state may be stale',
    });
    enqueueShellNotification(context, createNotification('warning', 'Shell status refresh failed; showing stale state.'));
  }
}

function bindShellStatusRefresh(context)
{
  if (context.refreshTimerId || !context.windowRef?.setInterval)
  {
    return;
  }

  const intervalMs = Math.max(5000, Number(context.shellStore?.state?.refreshIntervalMs ?? context.shellState?.refreshIntervalMs ?? 15000));
  context.refreshTimerId = context.windowRef.setInterval(() => {
    refreshGlobalLightState(context).catch(() => {
      // Refresh failures are reflected in shell state and notifications.
    });
  }, intervalMs);
}

async function submitGlobalPowerToggle(context, closeShellFrame)
{
  const currentPower = context.shellStore?.state?.power ?? context.shellState?.power;
  const nextPower = currentPower === 'on' ? 'off' : 'on';
  try
  {
    const api = await getShellApi();
    await setGlobalPower(api, nextPower);
    enqueueShellNotification(context, createNotification('success', `Global power set ${nextPower}.`));
    await refreshGlobalLightState(context);
    closeShellFrame(context, 'closed');
  }
  catch
  {
    enqueueShellNotification(context, createNotification('error', 'Global power update failed.'));
  }
}

export function bindShellChromeEnhancement(context, closeShellFrame)
{
  if (context.shellRoot.getAttribute('data-shell-chrome-bound') === 'true')
  {
    return;
  }

  context.shellRoot.setAttribute('data-shell-chrome-bound', 'true');
  applyShellChromeState(context, createShellChromeState());

  const controlHandlers = {
    onPowerToggle: async () => {
      await submitGlobalPowerToggle(context, closeShellFrame);
    },
    onBrightnessCommit: async (brightness, max) => {
      try
      {
        const api = await getShellApi();
        await setGlobalBrightness(api, brightness);
        enqueueShellNotification(context, createNotification('success', `Brightness set to ${formatBrightnessPercent(brightness, max)}.`));
        await refreshGlobalLightState(context);
      }
      catch
      {
        enqueueShellNotification(context, createNotification('error', 'Brightness update failed.'));
      }
    },
  };

  context.globalLightControls?.bindHandlers(controlHandlers);
  context.compactDock?.bindGlobalLightHandlers(controlHandlers);
}