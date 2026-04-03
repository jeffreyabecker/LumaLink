import './styles.css';
import { createApi } from './api/index.js';
import { resolvePhoneNavPlacement, resolveShellArea } from './shellRoots.js';
import { readShellOverview, writeCachedShellGlobalLight } from './shellOverview.js';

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
    notificationsRegion: shellRoot.querySelector('[data-shell-notifications-region]'),
    notificationsList: shellRoot.querySelector('[data-shell-notifications-list]'),
    powerToggle: shellRoot.querySelector('[data-shell-power-toggle]'),
    powerToggleLabel: shellRoot.querySelector('[data-shell-power-toggle-label]'),
    brightnessInput: shellRoot.querySelector('[data-shell-brightness-input]'),
    brightnessValue: shellRoot.querySelector('[data-shell-brightness-value]'),
    phoneNav: shellRoot.querySelector('[data-shell-phone-nav]'),
    dockPowerToggle: shellRoot.querySelector('[data-shell-dock-power-toggle]'),
    dockPowerLabel: shellRoot.querySelector('[data-shell-dock-power-label]'),
    dockBrightnessToggle: shellRoot.querySelector('[data-shell-dock-brightness-toggle]'),
    dockBrightnessValue: shellRoot.querySelector('[data-shell-dock-brightness-value]'),
    dockBrightnessInput: shellRoot.querySelector('[data-shell-dock-brightness-input]'),
    dockBrightnessPanelValue: shellRoot.querySelector('[data-shell-dock-brightness-panel-value]'),
    dockStatusToggle: shellRoot.querySelector('[data-shell-dock-status-toggle]'),
    dockStatusValue: shellRoot.querySelector('[data-shell-dock-status-value]'),
    dockPanelLabel: shellRoot.querySelector('[data-shell-dock-panel-label]'),
    dockPanelTitle: shellRoot.querySelector('[data-shell-dock-panel-title]'),
    dockPanels: Array.from(shellRoot.querySelectorAll?.('[data-shell-dock-panel]') ?? []),
    dockStatusSummary: shellRoot.querySelector('[data-shell-dock-status-summary]'),
    dockConnectionState: shellRoot.querySelector('[data-shell-dock-connection-state]'),
    dockRuntimeHealth: shellRoot.querySelector('[data-shell-dock-runtime-health]'),
    dockControlAuthority: shellRoot.querySelector('[data-shell-dock-control-authority]'),
    dockNotificationsList: shellRoot.querySelector('[data-shell-dock-notifications-list]'),
    phoneMoreToggle: shellRoot.querySelector('[data-shell-more-toggle]'),
    phoneMoreBackdrop: shellRoot.querySelector('[data-shell-more-backdrop]'),
    phoneMoreSurface: shellRoot.querySelector('[data-shell-phone-more-surface]'),
    phoneMoreDismiss: shellRoot.querySelector('[data-shell-more-dismiss]'),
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

function setNavigationExpandedState(context, expanded)
{
  context.shellRoot.setAttribute('data-shell-nav-open', expanded ? 'true' : 'false');
  context.navigationToggle?.setAttribute('aria-expanded', expanded ? 'true' : 'false');
  context.phoneMoreToggle?.setAttribute('aria-expanded', expanded ? 'true' : 'false');
}

function setMoreExpandedState(context, expanded)
{
  context.shellRoot.setAttribute('data-shell-more-open', expanded ? 'true' : 'false');
  setHidden(context.phoneMoreSurface, !expanded);
  setHidden(context.phoneMoreBackdrop, !expanded);
}

function setDockPanelState(context, panelName)
{
  const expanded = typeof panelName === 'string' && panelName.length > 0;
  context.shellRoot.setAttribute('data-shell-dock-panel', panelName ?? '');
  setMoreExpandedState(context, expanded);

  const panelTitles = {
    brightness: 'Brightness',
    status: 'Status',
  };
  const title = panelTitles[panelName] ?? 'Status';
  setElementText(context.dockPanelLabel, title);
  setElementText(context.dockPanelTitle, title);

  for (const panel of context.dockPanels ?? [])
  {
    const isActive = panel.getAttribute?.('data-shell-dock-panel') === panelName;
    setHidden(panel, !isActive);
  }

  context.dockBrightnessToggle?.setAttribute('aria-expanded', panelName === 'brightness' ? 'true' : 'false');
  context.dockStatusToggle?.setAttribute('aria-expanded', panelName === 'status' ? 'true' : 'false');
  context.phoneMoreToggle?.setAttribute('aria-expanded', panelName === 'menu' ? 'true' : 'false');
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
    setNavigationExpandedState(context, false);
    setDockPanelState(context, null);
  }

  if (breakpoint === 'tablet')
  {
    setNavigationExpandedState(context, false);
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
  return Array.from(context.phoneMoreSurface?.querySelectorAll?.('[data-shell-destination-id]') ?? []);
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
  setElementText(context.connectionState, state.connectionLabel);
  setTone(context.connectionState, state.connectionTone);
  setHidden(context.connectionState, !shouldShowConnectionPill(state));
  setElementText(context.dockConnectionState, state.connectionLabel);
  setTone(context.dockConnectionState, state.connectionTone);
  setElementText(context.runtimeHealth, state.runtimeLabel);
  setTone(context.runtimeHealth, state.runtimeTone);
  setHidden(context.runtimeHealth, !shouldShowRuntimePill(state));
  setElementText(context.dockRuntimeHealth, state.runtimeLabel);
  setTone(context.dockRuntimeHealth, state.runtimeTone);
  setElementText(context.controlAuthority, state.overrideSummary);
  setTone(context.controlAuthority, state.overrideVisible ? state.overrideTone : 'success');
  setHidden(context.controlAuthority, !shouldShowAuthorityPill(state));
  setElementText(context.dockControlAuthority, state.overrideSummary);
  setTone(context.dockControlAuthority, state.overrideVisible ? state.overrideTone : 'success');
  const compactSummaryVisible = false;
  setElementText(context.compactSummary, createCompactStatusSummary(context, state));
  setElementText(context.dockStatusSummary, state.statusSummary);
  setElementText(context.dockStatusValue, state.statusLevel === 'healthy' ? 'Ready' : 'Alert');
  setHidden(context.compactSummary, !compactSummaryVisible);
  setHidden(context.statusGroup, !shouldShowStatusGroup(context, state));
  context.shellRoot.setAttribute('data-shell-status-level', state.statusLevel);
  context.shellRoot.setAttribute('data-shell-freshness-level', state.freshnessLevel);
  context.shellRoot.setAttribute('data-shell-status-summary', state.statusSummary);
  context.shellRoot.setAttribute('data-shell-has-status-summary', hasHealthyStatusSummary(context, state) ? 'true' : 'false');
  context.dockStatusToggle?.setAttribute('data-status-level', state.statusLevel);
  context.dockStatusToggle?.setAttribute('data-status-alert', hasStatusAlert(state) ? 'true' : 'false');

  if (context.powerToggle)
  {
    const isOn = state.power === 'on';
    const toggleLabel = isOn ? 'On' : state.power === 'off' ? 'Off' : 'Power';
    const toggleAriaLabel = isOn ? 'Turn off global power' : 'Turn on global power';
    context.powerToggle.setAttribute('data-power', state.power);
    context.powerToggle.disabled = state.power === 'unknown';
    context.powerToggle.setAttribute('aria-label', state.power === 'unknown' ? 'Global power unavailable' : toggleAriaLabel);
    setElementText(context.powerToggleLabel, toggleLabel);
    context.dockPowerToggle?.setAttribute('data-power', state.power);
    context.dockPowerToggle?.setAttribute('aria-label', state.power === 'unknown' ? 'Global power unavailable' : toggleAriaLabel);
    if (context.dockPowerToggle)
    {
      context.dockPowerToggle.disabled = state.power === 'unknown';
    }
    setElementText(context.dockPowerLabel, toggleLabel);
  }

  if (context.brightnessInput)
  {
    context.brightnessInput.min = String(state.brightnessMin);
    context.brightnessInput.max = String(state.brightnessMax);
    context.brightnessInput.value = String(state.brightness);
    context.brightnessInput.disabled = state.brightnessEnabled === false;
  }

  if (context.dockBrightnessInput)
  {
    context.dockBrightnessInput.min = String(state.brightnessMin);
    context.dockBrightnessInput.max = String(state.brightnessMax);
    context.dockBrightnessInput.value = String(state.brightness);
    context.dockBrightnessInput.disabled = state.brightnessEnabled === false;
  }

  setElementText(context.brightnessValue, formatBrightnessPercent(state.brightness, state.brightnessMax));
  setElementText(context.dockBrightnessValue, formatBrightnessPercent(state.brightness, state.brightnessMax));
  setElementText(context.dockBrightnessPanelValue, formatBrightnessPercent(state.brightness, state.brightnessMax));
  renderShellNotifications(context);
  return state;
}

function clearList(node)
{
  if (!node?.removeChild || !node.firstChild)
  {
    return;
  }

  while (node.firstChild)
  {
    node.removeChild(node.firstChild);
  }
}

function renderShellNotifications(context)
{
  const notifications = context.shellState?.notifications ?? [];
  const list = context.notificationsList;
  const dockList = context.dockNotificationsList;
  setHidden(list, notifications.length === 0);
  setHidden(context.notificationsRegion, notifications.length === 0);
  setHidden(dockList, notifications.length === 0);

  if (!list && !dockList)
  {
    return;
  }

  clearList(list);
  clearList(dockList);
  if (!context.documentRef.createElement)
  {
    if (list)
    {
      list.items = notifications;
    }
    if (dockList)
    {
      dockList.items = notifications;
    }
    return;
  }

  for (const notification of notifications)
  {
    for (const targetList of [list, dockList])
    {
      if (!targetList)
      {
        continue;
      }

      const item = context.documentRef.createElement('li');
      item.className = 'picoled-shell__notification-item';
      item.setAttribute('data-level', notification.level);

      const text = context.documentRef.createElement('p');
      text.className = 'picoled-shell__notification-text';
      text.textContent = notification.message;
      item.appendChild(text);
      targetList.appendChild(item);
    }
  }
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
    writeCachedShellGlobalLight(globalLight, context.windowRef?.sessionStorage ?? globalThis.sessionStorage);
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
    setDockPanelState(context, null);
  }
  catch
  {
    enqueueShellNotification(context, createNotification('error', 'Global power update failed.'));
  }
}

function bindBrightnessInput(input, context)
{
  input?.addEventListener?.('input', (event) => {
    const value = Number(event?.target?.value ?? 0);
    const brightnessText = formatBrightnessPercent(value, Number(input?.max ?? 255));
    setElementText(context.brightnessValue, brightnessText);
    setElementText(context.dockBrightnessValue, brightnessText);
    setElementText(context.dockBrightnessPanelValue, brightnessText);
  });

  input?.addEventListener?.('change', async (event) => {
    const brightness = Number(event?.target?.value ?? 0);
    try
    {
      const api = await getShellApi();
      await setGlobalBrightness(api, brightness);
      enqueueShellNotification(context, createNotification('success', `Brightness set to ${formatBrightnessPercent(brightness, Number(input?.max ?? 255))}.`));
      await refreshGlobalLightState(context);
    }
    catch
    {
      enqueueShellNotification(context, createNotification('error', 'Brightness update failed.'));
    }
  });
}

export function bindShellChromeEnhancement(context)
{
  if (context.shellRoot.getAttribute('data-shell-chrome-bound') === 'true')
  {
    return;
  }

  context.shellRoot.setAttribute('data-shell-chrome-bound', 'true');
  applyShellChromeState(context, createShellChromeState(context));

  context.powerToggle?.addEventListener?.('click', async () => {
    await submitGlobalPowerToggle(context);
  });
  context.dockPowerToggle?.addEventListener?.('click', async () => {
    await submitGlobalPowerToggle(context);
  });

  bindBrightnessInput(context.brightnessInput, context);
  bindBrightnessInput(context.dockBrightnessInput, context);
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
      setMoreExpandedState(context, false);
      link.focus?.();
      return;
    }

    setMoreExpandedState(context, false);
  };

  context.phoneNav?.addEventListener?.('click', handleDestinationClick);
  context.phoneMoreSurface?.addEventListener?.('click', handleDestinationClick);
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
      setNavigationExpandedState(context, false);
      link.focus?.();
      return;
    }

    setPendingNavigationState(context, nextPageId);
    setNavigationExpandedState(context, false);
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

    const isOpen = context.shellRoot.getAttribute('data-shell-nav-open') === 'true';
    setDockPanelState(context, null);
    setNavigationExpandedState(context, !isOpen);
  });

  context.navigationDismiss?.addEventListener?.('click', () => {
    setNavigationExpandedState(context, false);
  });

  context.dockBrightnessToggle?.addEventListener?.('click', () => {
    const breakpoint = syncResponsiveShellState(context);
    if (!isCompactBreakpoint(breakpoint))
    {
      return;
    }

    const currentPanel = context.shellRoot.getAttribute('data-shell-dock-panel') ?? '';
    setNavigationExpandedState(context, false);
    setDockPanelState(context, currentPanel === 'brightness' ? null : 'brightness');
  });

  context.dockStatusToggle?.addEventListener?.('click', () => {
    const breakpoint = syncResponsiveShellState(context);
    if (!isCompactBreakpoint(breakpoint))
    {
      return;
    }

    const currentPanel = context.shellRoot.getAttribute('data-shell-dock-panel') ?? '';
    setNavigationExpandedState(context, false);
    setDockPanelState(context, currentPanel === 'status' ? null : 'status');
  });

  context.phoneMoreToggle?.addEventListener?.('click', () => {
    const breakpoint = syncResponsiveShellState(context);
    if (!isCompactBreakpoint(breakpoint))
    {
      return;
    }

    const isOpen = context.shellRoot.getAttribute('data-shell-nav-open') === 'true';
    setDockPanelState(context, null);
    setNavigationExpandedState(context, !isOpen);
  });

  context.phoneMoreBackdrop?.addEventListener?.('click', () => {
    setDockPanelState(context, null);
  });

  context.phoneMoreDismiss?.addEventListener?.('click', () => {
    setDockPanelState(context, null);
  });

  context.documentRef.addEventListener?.('keydown', (event) => {
    if (event.key === 'Escape')
    {
      setNavigationExpandedState(context, false);
      setDockPanelState(context, null);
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

  const moreIsCurrent = currentPhonePlacement === 'more';
  context.phoneMoreToggle?.classList?.toggle?.('is-current', moreIsCurrent);
  if (moreIsCurrent)
  {
    context.phoneMoreToggle?.setAttribute?.('data-current', 'true');
  }
  else
  {
    context.phoneMoreToggle?.removeAttribute?.('data-current');
  }
}