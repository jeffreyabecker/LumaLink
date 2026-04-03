import './styles.css';
import { createApi } from './api/index.js';
import { connectShellCompactDockHost } from './components/shellCompactDock.js';
import { connectShellGlobalLightControlsHost } from './components/shellGlobalLightControls.js';
import { connectShellNotificationsHost } from './components/shellNotifications.js';
import { resolvePhoneNavPlacement, resolveShellArea } from './shellRoots.js';
import { readShellOverview } from './shellOverview.js';

export { resolveShellArea } from './shellRoots.js';
export { resolvePhoneNavPlacement } from './shellRoots.js';

const RuntimeStatusEndpoint = '/api/system/runtime';
const GlobalLightEndpoint = '/api/system/global-light';
const GlobalLightPowerEndpoint = '/api/system/global-light/power';
const GlobalBrightnessEndpoint = '/api/system/global-light/brightness';

export function readShellContext(documentRef = document)
{
  const shellRoot = documentRef.querySelector('[data-shell-template][data-nav-root][data-current-page]');
  if (!shellRoot)
  {
    return null;
  }

  const globalLightControls = connectShellGlobalLightControlsHost(shellRoot.querySelector('[data-shell-global-light-controls]'));
  const notificationsHost = connectShellNotificationsHost(shellRoot.querySelector('[data-shell-notifications="desktop"]'), documentRef);
  const compactDock = connectShellCompactDockHost(shellRoot.querySelector('[data-shell-compact-dock]'), documentRef);

  return {
    shellRoot,
    shellTemplate: shellRoot.getAttribute('data-shell-template') ?? '',
    navRoot: shellRoot.getAttribute('data-nav-root') ?? '',
    currentPage: shellRoot.getAttribute('data-current-page') ?? '',
    pageRoot: documentRef.querySelector('[data-shell-slot="page"]'),
    navigationRoot: shellRoot.querySelector('[data-shell-navigation]'),
    navigationFrame: shellRoot.querySelector('[data-shell-nav-frame]'),
    navigationToggle: shellRoot.querySelector('[data-shell-nav-toggle]'),
    navigationDismiss: shellRoot.querySelector('[data-shell-nav-dismiss]'),
    statusGroup: shellRoot.querySelector('[data-shell-status-group]'),
    compactSummary: shellRoot.querySelector('[data-shell-compact-summary]'),
    connectionState: shellRoot.querySelector('[data-shell-connection-state]'),
    runtimeHealth: shellRoot.querySelector('[data-shell-runtime-health]'),
    controlAuthority: shellRoot.querySelector('[data-shell-control-authority]'),
    notificationsHost,
    globalLightControls,
    compactDock,
    refreshTimerId: null,
    windowRef: documentRef.defaultView ?? (typeof window !== 'undefined' ? window : null),
    documentRef,
  };
}

export function resolveShellBreakpoint(windowRef)
{
  const viewportWidth = windowRef?.innerWidth;
  if (typeof viewportWidth !== 'number')
  {
    return 'desktop';
  }

  if (viewportWidth <= 720)
  {
    return 'phone';
  }

  if (viewportWidth <= 1024)
  {
    return 'tablet';
  }

  return 'desktop';
}

function resolveShellFrameMode(context)
{
  return context.shellRoot.getAttribute('data-shell-frame-mode') || 'closed';
}

function setShellFrameMode(context, nextMode)
{
  const mode = ['closed', 'nav', 'brightness', 'status'].includes(nextMode) ? nextMode : 'closed';

  context.shellRoot.setAttribute('data-shell-frame-mode', mode);
  context.navigationToggle?.setAttribute('aria-expanded', mode === 'nav' ? 'true' : 'false');
  context.compactDock?.setFrameMode(mode);
}

function syncResponsiveShellState(context)
{
  const breakpoint = resolveShellBreakpoint(context.windowRef);
  const shellArea = resolveShellArea(context.navRoot);
  const phoneNavPlacement = resolvePhoneNavPlacement(context.navRoot);
  const statusDensity = isCompactBreakpoint(breakpoint) ? 'compact' : 'full';
  context.shellRoot.setAttribute('data-shell-breakpoint', breakpoint);
  context.shellRoot.setAttribute('data-shell-area', shellArea);
  context.shellRoot.setAttribute('data-shell-phone-nav-placement', phoneNavPlacement);
  context.shellRoot.setAttribute('data-shell-status-density', statusDensity);
  context.documentRef.documentElement.setAttribute('data-shell-breakpoint', breakpoint);
  context.documentRef.documentElement.setAttribute('data-shell-area', shellArea);
  context.documentRef.documentElement.setAttribute('data-shell-phone-nav-placement', phoneNavPlacement);
  context.documentRef.documentElement.setAttribute('data-shell-status-density', statusDensity);

  if (!isCompactBreakpoint(breakpoint))
  {
    setShellFrameMode(context, 'closed');
  }

  if (breakpoint === 'tablet')
  {
    if (resolveShellFrameMode(context) === 'nav')
    {
      setShellFrameMode(context, 'closed');
    }
  }

  return breakpoint;
}

function getNavigationLinks(context)
{
  return Array.from(context.navigationRoot?.querySelectorAll('[data-nav-id]') ?? []);
}

function clearPendingNavigationState(context)
{
  for (const link of getNavigationLinks(context))
  {
    link.classList.toggle('is-pending', false);
  }

  context.shellRoot.removeAttribute('data-shell-nav-pending');
  context.pageRoot?.removeAttribute('aria-busy');
}

function getDestinationLinks(context)
{
  return context.compactDock?.getDestinationLinks?.() ?? [];
}

function isCompactBreakpoint(breakpoint)
{
  return breakpoint === 'phone' || breakpoint === 'tablet';
}

function setElementText(element, value)
{
  if (!element)
  {
    return;
  }

  element.textContent = value;
}

function setHidden(element, hidden)
{
  if (!element)
  {
    return;
  }

  if (hidden)
  {
    element.setAttribute?.('hidden', 'hidden');
    return;
  }

  element.removeAttribute?.('hidden');
}

function setTone(element, tone)
{
  element?.setAttribute?.('data-tone', tone);
}

function hasStatusAlert(state)
{
  if (state.statusLevel === 'warning' || state.statusLevel === 'critical')
  {
    return true;
  }

  return (state.notifications ?? []).some((notification) => notification?.level === 'warning' || notification?.level === 'error');
}

function formatBrightnessPercent(brightness, max)
{
  if (typeof brightness !== 'number' || typeof max !== 'number' || max <= 0)
  {
    return '0%';
  }

  return `${Math.round((brightness / max) * 100)}%`;
}

function createCompactStatusSummary(context, state)
{
  const brightnessText = formatBrightnessPercent(state.brightness, state.brightnessMax);
  let powerSummary = 'Light unavailable';

  if (state.power === 'on')
  {
    powerSummary = `On ${brightnessText}`;
  }
  else if (state.power === 'off')
  {
    powerSummary = `Off ${brightnessText}`;
  }

  return [state.connectionLabel, state.runtimeLabel, state.overrideSummary, powerSummary]
    .filter((value) => typeof value === 'string' && value.length > 0)
    .join(' · ');
}

function shouldShowConnectionPill(state)
{
  return state.statusLevel !== 'healthy' || state.connectionTone !== 'success';
}

function shouldShowRuntimePill(state)
{
  return state.statusLevel !== 'healthy' || state.runtimeTone !== 'success';
}

function shouldShowAuthorityPill(state)
{
  return state.statusLevel !== 'healthy' || state.overrideVisible;
}

function hasHealthyStatusSummary(context, state)
{
  return state.statusLevel === 'healthy'
    && context.shellRoot.getAttribute('data-shell-status-density') !== 'compact'
    && typeof state.statusSummary === 'string'
    && state.statusSummary.length > 0;
}

function shouldShowStatusGroup(context, state)
{
  return hasHealthyStatusSummary(context, state)
    || shouldShowConnectionPill(state)
    || shouldShowRuntimePill(state)
    || shouldShowAuthorityPill(state);
}

function resolveHealthyStatusSummary(state)
{
  if (state.power === 'on')
  {
    return `Ready · Power on · ${formatBrightnessPercent(state.brightness, state.brightnessMax)}`;
  }

  if (state.power === 'off')
  {
    return `Ready · Power off · ${formatBrightnessPercent(state.brightness, state.brightnessMax)}`;
  }

  return 'Ready';
}

function resolveFullStatusSummary(state)
{
  if (state.statusLevel === 'healthy')
  {
    return resolveHealthyStatusSummary(state);
  }

  return [state.connectionLabel, state.runtimeLabel, state.overrideSummary]
    .filter((value) => typeof value === 'string' && value.length > 0)
    .join(' · ');
}

function resolveStatusLevel(state)
{
  if (state.connectionTone === 'danger' || state.runtimeTone === 'danger' || state.overrideTone === 'danger')
  {
    return 'critical';
  }

  if (state.overrideVisible || state.connectionTone === 'warning' || state.runtimeTone === 'warning')
  {
    return 'warning';
  }

  if (state.connectionTone === 'loading' || state.runtimeTone === 'loading')
  {
    return 'loading';
  }

  return 'healthy';
}

function resolveRuntimeHealth(runtimeStatus)
{
  if (!runtimeStatus)
  {
    return { label: 'Waiting for runtime', tone: 'loading' };
  }

  if (runtimeStatus.degraded)
  {
    return { label: 'Runtime degraded', tone: 'warning' };
  }

  if (runtimeStatus.ready)
  {
    return { label: 'Runtime ready', tone: 'success' };
  }

  if (String(runtimeStatus.lifecycleState || '').toLowerCase().includes('fault'))
  {
    return { label: 'Runtime faulted', tone: 'danger' };
  }

  return { label: 'Runtime starting', tone: 'loading' };
}

function createShellChromeProjection(context, state)
{
  const brightnessText = formatBrightnessPercent(state.brightness, state.brightnessMax);
  const powerAvailable = state.power === 'on' || state.power === 'off';
  const powerIsOn = state.power === 'on';
  const powerLabel = powerIsOn ? 'On' : state.power === 'off' ? 'Off' : 'Power';
  const powerAction = powerIsOn ? 'Turn off global power' : 'Turn on global power';
  const powerTitle = powerAvailable ? powerAction : 'Global power unavailable';

  return {
    connection: {
      label: state.connectionLabel,
      tone: state.connectionTone,
      visible: shouldShowConnectionPill(state),
    },
    runtime: {
      label: state.runtimeLabel,
      tone: state.runtimeTone,
      visible: shouldShowRuntimePill(state),
    },
    authority: {
      label: state.overrideSummary,
      tone: state.overrideVisible ? state.overrideTone : 'success',
      visible: shouldShowAuthorityPill(state),
    },
    status: {
      level: state.statusLevel,
      summary: state.statusSummary,
      compactSummary: createCompactStatusSummary(context, state),
      compactVisible: false,
      groupVisible: shouldShowStatusGroup(context, state),
      hasSummary: hasHealthyStatusSummary(context, state),
      alert: hasStatusAlert(state),
      dockValue: state.statusLevel === 'healthy' ? 'Ready' : 'Alert',
      dockTitle: `Status: ${state.statusSummary}`,
    },
    power: {
      state: state.power,
      label: powerLabel,
      disabled: !powerAvailable,
      ariaLabel: powerTitle,
      title: powerTitle,
    },
    brightness: {
      min: String(state.brightnessMin),
      max: String(state.brightnessMax),
      value: String(state.brightness),
      disabled: state.brightnessEnabled === false,
      text: brightnessText,
      dockTitle: `Brightness ${brightnessText}`,
    },
  };
}

function createNotification(level, message)
{
  return { level, message };
}

export function createShellChromeState(context)
{
  return {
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
  };
}

export function applyShellChromeState(context, nextState)
{
  const mergedState = {
    ...(context.shellState ?? createShellChromeState(context)),
    ...(nextState ?? {}),
  };

  mergedState.statusLevel = resolveStatusLevel(mergedState);
  mergedState.statusSummary = resolveFullStatusSummary(mergedState);
  context.shellState = mergedState;

  const state = context.shellState;
  const projection = createShellChromeProjection(context, state);
  setElementText(context.connectionState, projection.connection.label);
  setTone(context.connectionState, projection.connection.tone);
  setHidden(context.connectionState, !projection.connection.visible);
  setElementText(context.dockConnectionState, projection.connection.label);
  setTone(context.dockConnectionState, projection.connection.tone);
  setElementText(context.runtimeHealth, projection.runtime.label);
  setTone(context.runtimeHealth, projection.runtime.tone);
  setHidden(context.runtimeHealth, !projection.runtime.visible);
  setElementText(context.dockRuntimeHealth, projection.runtime.label);
  setTone(context.dockRuntimeHealth, projection.runtime.tone);
  setElementText(context.controlAuthority, projection.authority.label);
  setTone(context.controlAuthority, projection.authority.tone);
  setHidden(context.controlAuthority, !projection.authority.visible);
  setElementText(context.dockControlAuthority, projection.authority.label);
  setTone(context.dockControlAuthority, projection.authority.tone);
  setElementText(context.compactSummary, projection.status.compactSummary);
  setElementText(context.dockStatusSummary, projection.status.summary);
  setElementText(context.dockStatusValue, projection.status.dockValue);
  setHidden(context.compactSummary, !projection.status.compactVisible);
  setHidden(context.statusGroup, !projection.status.groupVisible);
  context.shellRoot.setAttribute('data-shell-status-level', projection.status.level);
  context.shellRoot.setAttribute('data-shell-freshness-level', state.freshnessLevel);
  context.shellRoot.setAttribute('data-shell-status-summary', projection.status.summary);
  context.shellRoot.setAttribute('data-shell-has-status-summary', projection.status.hasSummary ? 'true' : 'false');
  context.globalLightControls?.applyProjection(projection);
  context.notificationsHost?.setNotifications(state.notifications ?? []);
  context.compactDock?.applyProjection(projection, state.notifications ?? []);
  return state;
}

export function enqueueShellNotification(context, notification)
{
  const notifications = [...(context.shellState?.notifications ?? []), notification].slice(-4);
  return applyShellChromeState(context, { notifications });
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
    return context.shellState ?? createShellChromeState(context);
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

  return context.shellState;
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

  const intervalMs = Math.max(5000, Number(context.shellState?.refreshIntervalMs ?? 15000));
  context.refreshTimerId = context.windowRef.setInterval(() => {
    refreshGlobalLightState(context).catch(() => {
      // Refresh failures are reflected in shell state and notifications.
    });
  }, intervalMs);
}

async function submitGlobalPowerToggle(context)
{
  const nextPower = context.shellState?.power === 'on' ? 'off' : 'on';
  try
  {
    const api = await getShellApi();
    await setGlobalPower(api, nextPower);
    enqueueShellNotification(context, createNotification('success', `Global power set ${nextPower}.`));
    await refreshGlobalLightState(context);
    setShellFrameMode(context, 'closed');
  }
  catch
  {
    enqueueShellNotification(context, createNotification('error', 'Global power update failed.'));
  }
}

export function bindShellChromeEnhancement(context)
{
  if (context.shellRoot.getAttribute('data-shell-chrome-bound') === 'true')
  {
    return;
  }

  context.shellRoot.setAttribute('data-shell-chrome-bound', 'true');
  applyShellChromeState(context, createShellChromeState(context));

  const controlHandlers = {
    onPowerToggle: async () => {
      await submitGlobalPowerToggle(context);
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

function bindPhoneDestinationEnhancement(context)
{
  if (context.shellRoot.getAttribute('data-shell-destination-bound') === 'true')
  {
    return;
  }

  context.shellRoot.setAttribute('data-shell-destination-bound', 'true');

  const handleDestinationClick = (event) => {
    const link = event.target?.closest?.('[data-shell-destination-id]');
    if (!link)
    {
      return;
    }

    const destinationId = link.getAttribute('data-shell-destination-id') ?? '';
    if (!destinationId)
    {
      return;
    }

    if (destinationId === context.shellRoot.getAttribute('data-shell-destination-id'))
    {
      event.preventDefault?.();
      setShellFrameMode(context, 'closed');
      link.focus?.();
      return;
    }

    setShellFrameMode(context, 'closed');
  };

  context.compactDock?.bindDestinationHandler(handleDestinationClick);
}

function refineNavigationState(context)
{
  for (const link of getNavigationLinks(context))
  {
    const isCurrent = link.getAttribute('data-nav-id') === context.currentPage;
    link.classList.toggle('is-current', isCurrent);
    if (isCurrent)
    {
      link.setAttribute('aria-current', 'page');
    }
    else
    {
      link.removeAttribute('aria-current');
    }
  }
}

function setPendingNavigationState(context, nextPageId)
{
  for (const link of getNavigationLinks(context))
  {
    const isPending = link.getAttribute('data-nav-id') === nextPageId;
    link.classList.toggle('is-pending', isPending);
  }

  context.shellRoot.setAttribute('data-shell-nav-pending', nextPageId);
  context.pageRoot?.setAttribute('aria-busy', 'true');
}

export function bindNavigationEnhancement(context)
{
  if (!context.navigationRoot || context.navigationRoot.getAttribute?.('data-shell-navigation-bound') === 'true')
  {
    return;
  }

  context.navigationRoot.setAttribute?.('data-shell-navigation-bound', 'true');
  context.navigationRoot.addEventListener?.('click', (event) => {
    const link = event.target?.closest?.('[data-nav-id]');
    if (!link)
    {
      return;
    }

    const nextPageId = link.getAttribute('data-nav-id') ?? '';
    if (!nextPageId)
    {
      return;
    }

    if (nextPageId === context.currentPage)
    {
      event.preventDefault?.();
      clearPendingNavigationState(context);
      setShellFrameMode(context, 'closed');
      link.focus?.();
      return;
    }

    setPendingNavigationState(context, nextPageId);
    setShellFrameMode(context, 'closed');
  });
}

export function bindShellFrameEnhancement(context)
{
  if (context.shellRoot.getAttribute('data-shell-frame-bound') === 'true')
  {
    return;
  }

  context.shellRoot.setAttribute('data-shell-frame-bound', 'true');
  syncResponsiveShellState(context);
  refineDestinationState(context);

  context.navigationToggle?.addEventListener?.('click', () => {
    const breakpoint = syncResponsiveShellState(context);
    if (!isCompactBreakpoint(breakpoint))
    {
      return;
    }

    const isOpen = resolveShellFrameMode(context) === 'nav';
    setShellFrameMode(context, isOpen ? 'closed' : 'nav');
  });

  context.navigationDismiss?.addEventListener?.('click', () => {
    setShellFrameMode(context, 'closed');
  });

  context.compactDock?.bindFrameHandlers({
    onBrightnessToggle: () => {
      const breakpoint = syncResponsiveShellState(context);
      if (!isCompactBreakpoint(breakpoint))
      {
        return;
      }

      const currentMode = resolveShellFrameMode(context);
      setShellFrameMode(context, currentMode === 'brightness' ? 'closed' : 'brightness');
    },
    onStatusToggle: () => {
      const breakpoint = syncResponsiveShellState(context);
      if (!isCompactBreakpoint(breakpoint))
      {
        return;
      }

      const currentMode = resolveShellFrameMode(context);
      setShellFrameMode(context, currentMode === 'status' ? 'closed' : 'status');
    },
    onMenuToggle: () => {
      const breakpoint = syncResponsiveShellState(context);
      if (!isCompactBreakpoint(breakpoint))
      {
        return;
      }

      const isOpen = resolveShellFrameMode(context) === 'nav';
      setShellFrameMode(context, isOpen ? 'closed' : 'nav');
    },
    onBackdropDismiss: () => {
      setShellFrameMode(context, 'closed');
    },
    onDismiss: () => {
      setShellFrameMode(context, 'closed');
    },
  });

  context.documentRef.addEventListener?.('keydown', (event) => {
    if (event.key === 'Escape')
    {
      setShellFrameMode(context, 'closed');
    }
  });

  context.windowRef?.addEventListener?.('resize', () => {
    syncResponsiveShellState(context);
    applyShellChromeState(context, context.shellState ?? createShellChromeState(context));
  });
}

export function enhanceShell(documentRef = document)
{
  const context = readShellContext(documentRef);
  if (!context)
  {
    return null;
  }

  context.shellRoot.setAttribute('data-shell-enhanced', 'true');
  documentRef.documentElement.setAttribute('data-shell-template', context.shellTemplate);
  documentRef.documentElement.setAttribute('data-current-page', context.currentPage);
  clearPendingNavigationState(context);
  refineNavigationState(context);
  refineDestinationState(context);
  bindNavigationEnhancement(context);
  bindPhoneDestinationEnhancement(context);
  bindShellFrameEnhancement(context);
  bindShellChromeEnhancement(context);
  hydrateShellChrome(context).catch(() => {
    enqueueShellNotification(context, createNotification('error', 'Shell hydration failed.'));
  });
  return context;
}

if (typeof document !== 'undefined')
{
  enhanceShell(document);
}

function refineDestinationState(context)
{
  const currentDestinationId = context.shellRoot.getAttribute('data-shell-destination-id') ?? '';
  const currentPhonePlacement = context.shellRoot.getAttribute('data-shell-phone-nav-placement') ?? 'none';

  for (const link of getDestinationLinks(context))
  {
    const isCurrent = link.getAttribute('data-shell-destination-id') === currentDestinationId;
    link.classList?.toggle?.('is-current', isCurrent);
    if (isCurrent)
    {
      link.setAttribute?.('aria-current', 'page');
    }
    else
    {
      link.removeAttribute?.('aria-current');
    }
  }

  context.compactDock?.setMoreCurrent?.(currentPhonePlacement === 'more');
}