import { createShellProjection, resolveShellState } from './selectors.js';
import { createShellState } from './storeModel.js';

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

function renderShellChrome(app, state)
{
  const resolvedState = resolveShellState({
    ...createShellState(),
    ...(state ?? {}),
  });
  app.state = resolvedState;

  const projection = createShellProjection(app, resolvedState);
  setElementText(app.connectionState, projection.connection.label);
  setTone(app.connectionState, projection.connection.tone);
  setHidden(app.connectionState, !projection.connection.visible);
  setElementText(app.dockConnectionState, projection.connection.label);
  setTone(app.dockConnectionState, projection.connection.tone);
  setElementText(app.runtimeHealth, projection.runtime.label);
  setTone(app.runtimeHealth, projection.runtime.tone);
  setHidden(app.runtimeHealth, !projection.runtime.visible);
  setElementText(app.dockRuntimeHealth, projection.runtime.label);
  setTone(app.dockRuntimeHealth, projection.runtime.tone);
  setElementText(app.controlAuthority, projection.authority.label);
  setTone(app.controlAuthority, projection.authority.tone);
  setHidden(app.controlAuthority, !projection.authority.visible);
  setElementText(app.dockControlAuthority, projection.authority.label);
  setTone(app.dockControlAuthority, projection.authority.tone);
  setElementText(app.compactSummary, projection.status.compactSummary);
  setElementText(app.dockStatusSummary, projection.status.summary);
  setElementText(app.dockStatusValue, projection.status.dockValue);
  setHidden(app.compactSummary, !projection.status.compactVisible);
  setHidden(app.statusGroup, !projection.status.groupVisible);
  app.shellRoot.setAttribute('data-shell-status-level', projection.status.level);
  app.shellRoot.setAttribute('data-shell-freshness-level', resolvedState.freshnessLevel);
  app.shellRoot.setAttribute('data-shell-status-summary', projection.status.summary);
  app.shellRoot.setAttribute('data-shell-has-status-summary', projection.status.hasSummary ? 'true' : 'false');
  app.globalLightControls?.applyProjection(projection);
  app.notificationsHost?.setNotifications(resolvedState.notifications ?? []);
  app.compactDock?.applyProjection(projection, resolvedState.notifications ?? []);
}

function getNavigationLinks(app)
{
  return Array.from(app.navigationRoot?.querySelectorAll?.('[data-nav-id]') ?? []);
}

function getDestinationLinks(app)
{
  return app.compactDock?.getDestinationLinks?.() ?? [];
}

function renderNavigationState(app, state)
{
  for (const link of getNavigationLinks(app))
  {
    const isCurrent = link.getAttribute('data-nav-id') === app.currentPage;
    const isPending = link.getAttribute('data-nav-id') === state.navPendingPageId;
    link.classList?.toggle?.('is-current', isCurrent);
    link.classList?.toggle?.('is-pending', isPending);

    if (isCurrent)
    {
      link.setAttribute?.('aria-current', 'page');
    }
    else
    {
      link.removeAttribute?.('aria-current');
    }
  }

  if (state.navPendingPageId)
  {
    app.shellRoot.setAttribute('data-shell-nav-pending', state.navPendingPageId);
    app.pageRoot?.setAttribute('aria-busy', 'true');
  }
  else
  {
    app.shellRoot.removeAttribute('data-shell-nav-pending');
    app.pageRoot?.removeAttribute('aria-busy');
  }

  const currentDestinationId = app.shellRoot.getAttribute('data-shell-destination-id') ?? '';
  for (const link of getDestinationLinks(app))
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

  app.compactDock?.setMoreCurrent?.(state.phoneNavPlacement === 'more');
}

function renderResponsiveState(app, state)
{
  app.shellRoot.setAttribute('data-shell-breakpoint', state.breakpoint);
  app.shellRoot.setAttribute('data-shell-area', state.shellArea);
  app.shellRoot.setAttribute('data-shell-phone-nav-placement', state.phoneNavPlacement);
  app.shellRoot.setAttribute('data-shell-status-density', state.statusDensity);
  app.documentRef.documentElement.setAttribute('data-shell-breakpoint', state.breakpoint);
  app.documentRef.documentElement.setAttribute('data-shell-area', state.shellArea);
  app.documentRef.documentElement.setAttribute('data-shell-phone-nav-placement', state.phoneNavPlacement);
  app.documentRef.documentElement.setAttribute('data-shell-status-density', state.statusDensity);
}

function renderFrameState(app, state, normalizeFrameMode)
{
  const frameMode = normalizeFrameMode(state.frameMode);
  app.shellRoot.setAttribute('data-shell-frame-mode', frameMode);
  app.navigationToggle?.setAttribute('aria-expanded', frameMode === 'nav' ? 'true' : 'false');
  app.compactDock?.setFrameMode(frameMode);
}

export function renderShellView(app, state, normalizeFrameMode)
{
  app.shellRoot.setAttribute('data-shell-enhanced', 'true');
  app.documentRef.documentElement.setAttribute('data-shell-template', app.shellTemplate);
  app.documentRef.documentElement.setAttribute('data-current-page', app.currentPage);
  app.documentRef.documentElement.setAttribute('data-shell-area', app.shellArea);
  app.documentRef.documentElement.setAttribute('data-shell-phone-nav-placement', app.phoneNavPlacement);
  app.state = state;
  renderResponsiveState(app, state);
  renderFrameState(app, state, normalizeFrameMode);
  renderNavigationState(app, state);
  renderShellChrome(app, state);
}

export function bindShellView(store, app, actionKeys, normalizeFrameMode)
{
  const renderActionSet = new Set(actionKeys);
  store.addListener((event) => {
    if (!renderActionSet.has(event.actionKey))
    {
      return;
    }

    renderShellView(app, store.state, normalizeFrameMode);
  });
}