import { dispatchAction } from './store.js';

export function resolveBreakpoint(windowRef)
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

function resolveFrameMode(context)
{
  return context.store.state.frameMode ?? 'closed';
}

function resolveArea(context)
{
  return context.shellArea ?? context.shellRoot.getAttribute('data-shell-area') ?? 'unknown';
}

function resolvePhonePlacement(context)
{
  return context.phoneNavPlacement ?? context.shellRoot.getAttribute('data-shell-phone-nav-placement') ?? 'none';
}

export function setFrameMode(context, nextMode)
{
  const mode = ['closed', 'nav', 'brightness', 'status'].includes(nextMode) ? nextMode : 'closed';
  return dispatchAction(context, 'setFrameMode', mode);
}

function isCompactBreakpoint(breakpoint)
{
  return breakpoint === 'phone' || breakpoint === 'tablet';
}

function syncResponsiveState(context)
{
  const breakpoint = resolveBreakpoint(context.windowRef);
  const statusDensity = isCompactBreakpoint(breakpoint) ? 'compact' : 'full';
  let frameMode = resolveFrameMode(context);

  if (!isCompactBreakpoint(breakpoint))
  {
    frameMode = 'closed';
  }

  if (breakpoint === 'tablet' && frameMode === 'nav')
  {
    frameMode = 'closed';
  }

  dispatchAction(context, 'syncResponsiveState', {
    breakpoint,
    shellArea: resolveArea(context),
    phoneNavPlacement: resolvePhonePlacement(context),
    statusDensity,
    frameMode,
  });

  return breakpoint;
}

export function clearPendingNavigation(context)
{
  dispatchAction(context, 'clearNavigationPending');
}

function setPendingNavigation(context, nextPageId)
{
  dispatchAction(context, 'setNavigationPending', nextPageId);
}

export function bindPhoneDestinationEnhancement(context)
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
      setFrameMode(context, 'closed');
      link.focus?.();
      return;
    }

    setFrameMode(context, 'closed');
  };

  context.compactDock?.bindDestinationHandler(handleDestinationClick);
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
      clearPendingNavigation(context);
      setFrameMode(context, 'closed');
      link.focus?.();
      return;
    }

    setPendingNavigation(context, nextPageId);
    setFrameMode(context, 'closed');
  });
}

export function bindFrameEnhancement(context)
{
  if (context.shellRoot.getAttribute('data-shell-frame-bound') === 'true')
  {
    return;
  }

  context.shellRoot.setAttribute('data-shell-frame-bound', 'true');
  syncResponsiveState(context);

  context.navigationToggle?.addEventListener?.('click', () => {
    const breakpoint = syncResponsiveState(context);
    if (!isCompactBreakpoint(breakpoint))
    {
      return;
    }

    const isOpen = resolveFrameMode(context) === 'nav';
    setFrameMode(context, isOpen ? 'closed' : 'nav');
  });

  context.navigationDismiss?.addEventListener?.('click', () => {
    setFrameMode(context, 'closed');
  });

  context.compactDock?.bindFrameHandlers({
    onBrightnessToggle: () => {
      const breakpoint = syncResponsiveState(context);
      if (!isCompactBreakpoint(breakpoint))
      {
        return;
      }

      const currentMode = resolveFrameMode(context);
      setFrameMode(context, currentMode === 'brightness' ? 'closed' : 'brightness');
    },
    onStatusToggle: () => {
      const breakpoint = syncResponsiveState(context);
      if (!isCompactBreakpoint(breakpoint))
      {
        return;
      }

      const currentMode = resolveFrameMode(context);
      setFrameMode(context, currentMode === 'status' ? 'closed' : 'status');
    },
    onMenuToggle: () => {
      const breakpoint = syncResponsiveState(context);
      if (!isCompactBreakpoint(breakpoint))
      {
        return;
      }

      const isOpen = resolveFrameMode(context) === 'nav';
      setFrameMode(context, isOpen ? 'closed' : 'nav');
    },
    onBackdropDismiss: () => {
      setFrameMode(context, 'closed');
    },
    onDismiss: () => {
      setFrameMode(context, 'closed');
    },
  });

  context.documentRef.addEventListener?.('keydown', (event) => {
    if (event.key === 'Escape')
    {
      setFrameMode(context, 'closed');
    }
  });

  context.windowRef?.addEventListener?.('resize', () => {
    syncResponsiveState(context);
  });
}

export function initializeNavigationState(context)
{
  syncResponsiveState(context);
  clearPendingNavigation(context);
}