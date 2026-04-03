import { resolvePhoneNavPlacement, resolveShellArea } from './shellRoots.js';
import { dispatchShellAction } from './shellStore.js';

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
  return context.shellStore.state.frameMode ?? 'closed';
}

export function setShellFrameMode(context, nextMode)
{
  const mode = ['closed', 'nav', 'brightness', 'status'].includes(nextMode) ? nextMode : 'closed';
  return dispatchShellAction(context, 'setFrameMode', mode);
}

function isCompactBreakpoint(breakpoint)
{
  return breakpoint === 'phone' || breakpoint === 'tablet';
}

function syncResponsiveShellState(context)
{
  const breakpoint = resolveShellBreakpoint(context.windowRef);
  const shellArea = resolveShellArea(context.navRoot);
  const phoneNavPlacement = resolvePhoneNavPlacement(context.navRoot);
  const statusDensity = isCompactBreakpoint(breakpoint) ? 'compact' : 'full';
  let frameMode = resolveShellFrameMode(context);

  if (!isCompactBreakpoint(breakpoint))
  {
    frameMode = 'closed';
  }

  if (breakpoint === 'tablet' && frameMode === 'nav')
  {
    frameMode = 'closed';
  }

  dispatchShellAction(context, 'syncResponsiveState', {
    breakpoint,
    shellArea,
    phoneNavPlacement,
    statusDensity,
    frameMode,
  });

  return breakpoint;
}

export function clearPendingNavigationState(context)
{
  dispatchShellAction(context, 'clearNavigationPending');
}

function setPendingNavigationState(context, nextPageId)
{
  dispatchShellAction(context, 'setNavigationPending', nextPageId);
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
      setShellFrameMode(context, 'closed');
      link.focus?.();
      return;
    }

    setShellFrameMode(context, 'closed');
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
  });
}

export function initializeShellNavigationState(context)
{
  syncResponsiveShellState(context);
  clearPendingNavigationState(context);
}