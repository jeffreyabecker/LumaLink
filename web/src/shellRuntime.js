import './styles.css';
import { resolvePhoneNavPlacement, resolveShellArea } from './shellRoots.js';
import { readShellOverview } from './shellOverview.js';

export { resolveShellArea } from './shellRoots.js';
export { resolvePhoneNavPlacement } from './shellRoots.js';

const GlobalLightStateEndpoint = '/api/system/global-light-state';
const GlobalBrightnessEndpoint = '/api/system/global-brightness';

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
    deviceName: shellRoot.querySelector('[data-shell-device-name]'),
    connectionState: shellRoot.querySelector('[data-shell-connection-state]'),
    runtimeHealth: shellRoot.querySelector('[data-shell-runtime-health]'),
    notificationsRegion: shellRoot.querySelector('[data-shell-notifications-region]'),
    notificationsEmpty: shellRoot.querySelector('[data-shell-notifications-empty]'),
    notificationsList: shellRoot.querySelector('[data-shell-notifications-list]'),
    overrideBanner: shellRoot.querySelector('[data-shell-override-banner]'),
    overrideSummary: shellRoot.querySelector('[data-shell-override-summary]'),
    overrideDetail: shellRoot.querySelector('[data-shell-override-detail]'),
    controlStatus: shellRoot.querySelector('[data-shell-control-status]'),
    scopeSummary: shellRoot.querySelector('[data-shell-scope-summary]'),
    powerToggle: shellRoot.querySelector('[data-shell-power-toggle]'),
    brightnessInput: shellRoot.querySelector('[data-shell-brightness-input]'),
    brightnessValue: shellRoot.querySelector('[data-shell-brightness-value]'),
    phoneNav: shellRoot.querySelector('[data-shell-phone-nav]'),
    phoneMoreToggle: shellRoot.querySelector('[data-shell-more-toggle]'),
    phoneMoreBackdrop: shellRoot.querySelector('[data-shell-more-backdrop]'),
    phoneMoreSurface: shellRoot.querySelector('[data-shell-phone-more-surface]'),
    phoneMoreDismiss: shellRoot.querySelector('[data-shell-more-dismiss]'),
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

  const rootLabel = context.shellRoot.getAttribute('data-shell-nav-root-label') ?? context.navRoot;
  return [state.connectionLabel, state.runtimeLabel, powerSummary, rootLabel].join(' · ');
}

function resolveDeviceIdentity(windowRef)
{
  const hostname = windowRef?.location?.hostname?.trim?.();
  return hostname || 'PicoLED Device';
}

function resolveScopeSummary(context)
{
  const pageTitle = context.shellRoot.getAttribute('data-shell-page-title') ?? context.currentPage;
  const rootLabel = context.shellRoot.getAttribute('data-shell-nav-root-label') ?? context.navRoot;
  return `${pageTitle} in ${rootLabel}`;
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
    deviceName: resolveDeviceIdentity(context.windowRef),
    connectionLabel: 'Connecting',
    connectionTone: 'loading',
    runtimeLabel: 'Waiting for runtime',
    runtimeTone: 'loading',
    power: 'unknown',
    brightness: 0,
    brightnessMin: 0,
    brightnessMax: 255,
    brightnessEnabled: false,
    controlStatus: 'Waiting for shell hydration.',
    scopeSummary: resolveScopeSummary(context),
    overrideVisible: false,
    overrideTone: 'warning',
    overrideSummary: 'Local control active',
    overrideDetail: '',
    notifications: [],
  };
}

export function applyShellChromeState(context, nextState)
{
  context.shellState = {
    ...(context.shellState ?? createShellChromeState(context)),
    ...(nextState ?? {}),
  };

  const state = context.shellState;
  setElementText(context.deviceName, state.deviceName);
  setElementText(context.connectionState, state.connectionLabel);
  setTone(context.connectionState, state.connectionTone);
  setElementText(context.runtimeHealth, state.runtimeLabel);
  setTone(context.runtimeHealth, state.runtimeTone);
  if (context.overrideBanner)
  {
    setHidden(context.overrideBanner, !state.overrideVisible);
    context.overrideBanner.setAttribute('data-tone', state.overrideTone);
  }
  setElementText(context.overrideSummary, state.overrideSummary);
  setElementText(context.overrideDetail, state.overrideDetail);
  setElementText(context.controlStatus, state.controlStatus);
  setElementText(context.scopeSummary, state.scopeSummary);
  setElementText(context.compactSummary, createCompactStatusSummary(context, state));
  setHidden(context.compactSummary, context.shellRoot.getAttribute('data-shell-status-density') !== 'compact');

  if (context.powerToggle)
  {
    const isOn = state.power === 'on';
    context.powerToggle.setAttribute('data-power', state.power);
    context.powerToggle.disabled = state.power === 'unknown';
    setElementText(context.powerToggle, isOn ? 'Turn off' : 'Turn on');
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
  const compact = context.shellRoot.getAttribute('data-shell-status-density') === 'compact';
  setHidden(context.notificationsEmpty, notifications.length > 0);
  setHidden(list, notifications.length === 0);
  setHidden(context.notificationsRegion, compact && notifications.length === 0);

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
    deviceName: resolveDeviceIdentity(context.windowRef),
    connectionLabel: runtimeStatus || globalLight ? 'Connected' : 'Unavailable',
    connectionTone: runtimeStatus || globalLight ? 'success' : 'danger',
    runtimeLabel: runtimeHealth.label,
    runtimeTone: runtimeHealth.tone,
    power: globalLight?.power ?? 'unknown',
    brightness: globalLight?.brightness ?? 0,
    brightnessMin: globalLight?.brightnessRange?.min ?? 0,
    brightnessMax: globalLight?.brightnessRange?.max ?? 255,
    brightnessEnabled: !!globalLight,
    controlStatus: globalLight
      ? `Power ${globalLight.power}; brightness ${formatBrightnessPercent(globalLight.brightness, globalLight.brightnessRange?.max ?? 255)}`
      : 'Global controls unavailable.',
    scopeSummary: resolveScopeSummary(context),
    overrideVisible: overview.diagnostics.active,
    overrideTone: overview.diagnostics.tone,
    overrideSummary: overview.diagnostics.summary,
    overrideDetail: overview.diagnostics.detail,
  };

  applyShellChromeState(context, nextState);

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
    const globalLight = await requestJson(GlobalLightEndpoint);
    applyShellChromeState(context, {
      power: globalLight?.power ?? 'unknown',
      brightness: globalLight?.brightness ?? 0,
      brightnessMin: globalLight?.brightnessRange?.min ?? 0,
      brightnessMax: globalLight?.brightnessRange?.max ?? 255,
      brightnessEnabled: !!globalLight,
      controlStatus: globalLight
        ? `Power ${globalLight.power}; brightness ${formatBrightnessPercent(globalLight.brightness, globalLight.brightnessRange?.max ?? 255)}`
        : 'Global controls unavailable.',
    });
  }
  catch
  {
    enqueueShellNotification(context, createNotification('error', 'Global light state refresh failed.'));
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