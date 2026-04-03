import { resolvePhoneNavPlacement, resolveShellArea } from './shellRoots.js';
import { applyShellChromeState, createShellChromeState } from './shellChromeState.js';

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

export function setShellFrameMode(context, nextMode)
{
  const mode = ['closed', 'nav', 'brightness', 'status'].includes(nextMode) ? nextMode : 'closed';

  context.shellRoot.setAttribute('data-shell-frame-mode', mode);
  context.navigationToggle?.setAttribute('aria-expanded', mode === 'nav' ? 'true' : 'false');
  context.compactDock?.setFrameMode(mode);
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

  if (breakpoint === 'tablet' && resolveShellFrameMode(context) === 'nav')
  {
    setShellFrameMode(context, 'closed');
  }

  return breakpoint;
}

function getNavigationLinks(context)
{
  return Array.from(context.navigationRoot?.querySelectorAll('[data-nav-id]') ?? []);
}

function getDestinationLinks(context)
{
  return context.compactDock?.getDestinationLinks?.() ?? [];
}

export function clearPendingNavigationState(context)
{
  for (const link of getNavigationLinks(context))
  {
    link.classList.toggle('is-pending', false);
  }

  context.shellRoot.removeAttribute('data-shell-nav-pending');
  context.pageRoot?.removeAttribute('aria-busy');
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

export function refineDestinationState(context)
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
    applyShellChromeState(context, context.shellState ?? createShellChromeState());
  });
}

export function initializeShellNavigationState(context)
{
  clearPendingNavigationState(context);
  refineNavigationState(context);
  refineDestinationState(context);
}