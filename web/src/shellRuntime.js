import './styles.css';
import { resolvePhoneNavPlacement, resolveShellArea } from './shellRoots.js';
import { readShellOverview, writeCachedShellGlobalLight } from './shellOverview.js';

export { resolveShellArea } from './shellRoots.js';
export { resolvePhoneNavPlacement } from './shellRoots.js';

const GlobalLightStateEndpoint = '/api/system/global-light-state';
const GlobalBrightnessEndpoint = '/api/system/global-brightness';
const RuntimeStatusEndpoint = '/api/system/runtime/status';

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
}

function setMoreExpandedState(context, expanded)
{
  context.shellRoot.setAttribute('data-shell-more-open', expanded ? 'true' : 'false');
  context.phoneMoreToggle?.setAttribute('aria-expanded', expanded ? 'true' : 'false');
  setHidden(context.phoneMoreSurface, !expanded);
  setHidden(context.phoneMoreBackdrop, !expanded);
}

function syncResponsiveShellState(context)
{
  const breakpoint = resolveShellBreakpoint(context.windowRef);
  const shellArea = resolveShellArea(context.navRoot);
  const phoneNavPlacement = resolvePhoneNavPlacement(context.navRoot);
  const statusDensity = breakpoint === 'phone' ? 'compact' : 'full';
  context.shellRoot.setAttribute('data-shell-breakpoint', breakpoint);
  context.shellRoot.setAttribute('data-shell-area', shellArea);
  context.shellRoot.setAttribute('data-shell-phone-nav-placement', phoneNavPlacement);
  context.shellRoot.setAttribute('data-shell-status-density', statusDensity);
  context.documentRef.documentElement.setAttribute('data-shell-breakpoint', breakpoint);
  context.documentRef.documentElement.setAttribute('data-shell-area', shellArea);
  context.documentRef.documentElement.setAttribute('data-shell-phone-nav-placement', phoneNavPlacement);
  context.documentRef.documentElement.setAttribute('data-shell-status-density', statusDensity);

  if (breakpoint !== 'phone')
  {
    setNavigationExpandedState(context, false);
    setMoreExpandedState(context, false);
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
  return [
    ...Array.from(context.phoneNav?.querySelectorAll?.('[data-shell-destination-id]') ?? []),
    ...Array.from(context.phoneMoreSurface?.querySelectorAll?.('[data-shell-destination-id]') ?? []),
  ];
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
  setElementText(context.runtimeHealth, state.runtimeLabel);
  setTone(context.runtimeHealth, state.runtimeTone);
  setHidden(context.runtimeHealth, !shouldShowRuntimePill(state));
  setElementText(context.controlAuthority, state.overrideSummary);
  setTone(context.controlAuthority, state.overrideVisible ? state.overrideTone : 'success');
  setHidden(context.controlAuthority, !shouldShowAuthorityPill(state));
  setElementText(context.compactSummary, createCompactStatusSummary(context, state));
  setHidden(context.compactSummary, context.shellRoot.getAttribute('data-shell-status-density') !== 'compact');
  context.shellRoot.setAttribute('data-shell-status-level', state.statusLevel);
  context.shellRoot.setAttribute('data-shell-freshness-level', state.freshnessLevel);
  context.shellRoot.setAttribute('data-shell-status-summary', state.statusSummary);

  if (context.powerToggle)
  {
    const isOn = state.power === 'on';
    const toggleLabel = isOn ? 'On' : state.power === 'off' ? 'Off' : 'Power';
    const toggleAriaLabel = isOn ? 'Turn off global power' : 'Turn on global power';
    context.powerToggle.setAttribute('data-power', state.power);
    context.powerToggle.disabled = state.power === 'unknown';
    context.powerToggle.setAttribute('aria-label', state.power === 'unknown' ? 'Global power unavailable' : toggleAriaLabel);
    setElementText(context.powerToggleLabel, toggleLabel);
  }

  if (context.brightnessInput)
  {
    context.brightnessInput.min = String(state.brightnessMin);
    context.brightnessInput.max = String(state.brightnessMax);
    context.brightnessInput.value = String(state.brightness);
    context.brightnessInput.disabled = state.brightnessEnabled === false;
  }

  setElementText(context.brightnessValue, formatBrightnessPercent(state.brightness, state.brightnessMax));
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
  setHidden(list, notifications.length === 0);
  setHidden(context.notificationsRegion, notifications.length === 0);

  if (!list)
  {
    return;
  }

  clearList(list);
  if (!context.documentRef.createElement)
  {
    list.items = notifications;
    return;
  }

  for (const notification of notifications)
  {
    const item = context.documentRef.createElement('li');
    item.className = 'picoled-shell__notification-item';
    item.setAttribute('data-level', notification.level);

    const text = context.documentRef.createElement('p');
    text.className = 'picoled-shell__notification-text';
    text.textContent = notification.message;
    item.appendChild(text);
    list.appendChild(item);
  }
}

export function enqueueShellNotification(context, notification)
{
  const notifications = [...(context.shellState?.notifications ?? []), notification].slice(-4);
  return applyShellChromeState(context, { notifications });
}

async function requestJson(endpoint, init)
{
  const response = await fetch(endpoint, {
    headers: {
      Accept: 'application/json',
      ...(init?.body ? { 'Content-Type': 'application/json' } : {}),
    },
    ...init,
  });

  if (!response.ok)
  {
    throw new Error(`${init?.method ?? 'GET'} ${endpoint} -> HTTP ${response.status}`);
  }

  return response.status === 204 ? null : response.json();
}

function shouldHydrateShell(context)
{
  return typeof fetch === 'function' && /^https?:$/.test(context.windowRef?.location?.protocol ?? '');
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
    const [runtimeStatus, globalLight] = await Promise.all([
      requestJson(RuntimeStatusEndpoint),
      requestJson(GlobalLightEndpoint),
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

export function bindShellChromeEnhancement(context)
{
  if (context.shellRoot.getAttribute('data-shell-chrome-bound') === 'true')
  {
    return;
  }

  context.shellRoot.setAttribute('data-shell-chrome-bound', 'true');
  applyShellChromeState(context, createShellChromeState(context));

  context.powerToggle?.addEventListener?.('click', async () => {
    const nextPower = context.shellState?.power === 'on' ? 'off' : 'on';
    try
    {
      await requestJson(GlobalLightStateEndpoint, {
        method: 'POST',
        body: JSON.stringify({ state: nextPower }),
      });
      enqueueShellNotification(context, createNotification('success', `Global power set ${nextPower}.`));
      await refreshGlobalLightState(context);
    }
    catch
    {
      enqueueShellNotification(context, createNotification('error', 'Global power update failed.'));
    }
  });

  context.brightnessInput?.addEventListener?.('input', (event) => {
    const value = Number(event?.target?.value ?? 0);
    setElementText(context.brightnessValue, formatBrightnessPercent(value, Number(context.brightnessInput?.max ?? 255)));
  });

  context.brightnessInput?.addEventListener?.('change', async (event) => {
    const brightness = Number(event?.target?.value ?? 0);
    try
    {
      await requestJson(GlobalBrightnessEndpoint, {
        method: 'POST',
        body: JSON.stringify({ brightness }),
      });
      enqueueShellNotification(context, createNotification('success', `Brightness set to ${formatBrightnessPercent(brightness, Number(context.brightnessInput?.max ?? 255))}.`));
      await refreshGlobalLightState(context);
    }
    catch
    {
      enqueueShellNotification(context, createNotification('error', 'Brightness update failed.'));
    }
  });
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
    if (breakpoint !== 'phone')
    {
      return;
    }

    const isOpen = context.shellRoot.getAttribute('data-shell-nav-open') === 'true';
    setMoreExpandedState(context, false);
    setNavigationExpandedState(context, !isOpen);
  });

  context.navigationDismiss?.addEventListener?.('click', () => {
    setNavigationExpandedState(context, false);
  });

  context.phoneMoreToggle?.addEventListener?.('click', () => {
    const breakpoint = syncResponsiveShellState(context);
    if (breakpoint !== 'phone')
    {
      return;
    }

    const isOpen = context.shellRoot.getAttribute('data-shell-more-open') === 'true';
    setNavigationExpandedState(context, false);
    setMoreExpandedState(context, !isOpen);
  });

  context.phoneMoreBackdrop?.addEventListener?.('click', () => {
    setMoreExpandedState(context, false);
  });

  context.phoneMoreDismiss?.addEventListener?.('click', () => {
    setMoreExpandedState(context, false);
  });

  context.documentRef.addEventListener?.('keydown', (event) => {
    if (event.key === 'Escape')
    {
      setNavigationExpandedState(context, false);
      setMoreExpandedState(context, false);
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