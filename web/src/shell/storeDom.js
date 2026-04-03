import { renderState } from './state.js';

function getNavigationLinks(context)
{
  return Array.from(context.navigationRoot?.querySelectorAll?.('[data-nav-id]') ?? []);
}

function getDestinationLinks(context)
{
  return context.compactDock?.getDestinationLinks?.() ?? [];
}

function renderNavigationState(context, state)
{
  for (const link of getNavigationLinks(context))
  {
    const isCurrent = link.getAttribute('data-nav-id') === context.currentPage;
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
    context.shellRoot.setAttribute('data-shell-nav-pending', state.navPendingPageId);
    context.pageRoot?.setAttribute('aria-busy', 'true');
  }
  else
  {
    context.shellRoot.removeAttribute('data-shell-nav-pending');
    context.pageRoot?.removeAttribute('aria-busy');
  }

  const currentDestinationId = context.shellRoot.getAttribute('data-shell-destination-id') ?? '';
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

  context.compactDock?.setMoreCurrent?.(state.phoneNavPlacement === 'more');
}

function renderResponsiveState(context, state)
{
  context.shellRoot.setAttribute('data-shell-breakpoint', state.breakpoint);
  context.shellRoot.setAttribute('data-shell-area', state.shellArea);
  context.shellRoot.setAttribute('data-shell-phone-nav-placement', state.phoneNavPlacement);
  context.shellRoot.setAttribute('data-shell-status-density', state.statusDensity);
  context.documentRef.documentElement.setAttribute('data-shell-breakpoint', state.breakpoint);
  context.documentRef.documentElement.setAttribute('data-shell-area', state.shellArea);
  context.documentRef.documentElement.setAttribute('data-shell-phone-nav-placement', state.phoneNavPlacement);
  context.documentRef.documentElement.setAttribute('data-shell-status-density', state.statusDensity);
}

function renderFrameState(context, state, normalizeFrameMode)
{
  const frameMode = normalizeFrameMode(state.frameMode);
  context.shellRoot.setAttribute('data-shell-frame-mode', frameMode);
  context.navigationToggle?.setAttribute('aria-expanded', frameMode === 'nav' ? 'true' : 'false');
  context.compactDock?.setFrameMode(frameMode);
}

export function render(context, state, normalizeFrameMode)
{
  context.shellRoot.setAttribute('data-shell-enhanced', 'true');
  context.documentRef.documentElement.setAttribute('data-shell-template', context.shellTemplate);
  context.documentRef.documentElement.setAttribute('data-current-page', context.currentPage);
  context.documentRef.documentElement.setAttribute('data-shell-area', context.shellArea);
  context.documentRef.documentElement.setAttribute('data-shell-phone-nav-placement', context.phoneNavPlacement);
  context.state = state;
  renderResponsiveState(context, state);
  renderFrameState(context, state, normalizeFrameMode);
  renderNavigationState(context, state);
  renderState(context, state);
}

export function bindRendering(store, context, actionKeys, normalizeFrameMode)
{
  const renderActionSet = new Set(actionKeys);
  store.addListener((event) => {
    if (!renderActionSet.has(event.actionKey))
    {
      return;
    }

    render(context, store.state, normalizeFrameMode);
  });
}