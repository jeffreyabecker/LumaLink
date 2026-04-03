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

function resolveFrameMode(app)
{
  return app.store.state.frameMode ?? 'closed';
}

function resolveArea(app)
{
  return app.shellArea ?? app.shellRoot.getAttribute('data-shell-area') ?? 'unknown';
}

function resolvePhonePlacement(app)
{
  return app.phoneNavPlacement ?? app.shellRoot.getAttribute('data-shell-phone-nav-placement') ?? 'none';
}

export function setShellFrameMode(app, nextMode)
{
  const mode = ['closed', 'nav', 'brightness', 'status'].includes(nextMode) ? nextMode : 'closed';
  return app.dispatch('setFrameMode', mode);
}

function isCompactBreakpoint(breakpoint)
{
  return breakpoint === 'phone' || breakpoint === 'tablet';
}

function syncResponsiveState(app)
{
  const breakpoint = resolveShellBreakpoint(app.windowRef);
  const statusDensity = isCompactBreakpoint(breakpoint) ? 'compact' : 'full';
  let frameMode = resolveFrameMode(app);

  if (!isCompactBreakpoint(breakpoint))
  {
    frameMode = 'closed';
  }

  if (breakpoint === 'tablet' && frameMode === 'nav')
  {
    frameMode = 'closed';
  }

  app.dispatch('syncResponsiveState', {
    breakpoint,
    shellArea: resolveArea(app),
    phoneNavPlacement: resolvePhonePlacement(app),
    statusDensity,
    frameMode,
  });

  return breakpoint;
}

export function clearPendingShellNavigation(app)
{
  app.dispatch('clearNavigationPending');
}

function setPendingNavigation(app, nextPageId)
{
  app.dispatch('setNavigationPending', nextPageId);
}

export function bindShellDestinationNavigation(app)
{
  if (app.shellRoot.getAttribute('data-shell-destination-bound') === 'true')
  {
    return;
  }

  app.shellRoot.setAttribute('data-shell-destination-bound', 'true');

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

    if (destinationId === app.shellRoot.getAttribute('data-shell-destination-id'))
    {
      event.preventDefault?.();
      setShellFrameMode(app, 'closed');
      link.focus?.();
      return;
    }

    setShellFrameMode(app, 'closed');
  };

  app.compactDock?.bindDestinationHandler(handleDestinationClick);
}

export function bindShellNavigation(app)
{
  if (!app.navigationRoot || app.navigationRoot.getAttribute?.('data-shell-navigation-bound') === 'true')
  {
    return;
  }

  app.navigationRoot.setAttribute?.('data-shell-navigation-bound', 'true');
  app.navigationRoot.addEventListener?.('click', (event) => {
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

    if (nextPageId === app.currentPage)
    {
      event.preventDefault?.();
      clearPendingShellNavigation(app);
      setShellFrameMode(app, 'closed');
      link.focus?.();
      return;
    }

    setPendingNavigation(app, nextPageId);
    setShellFrameMode(app, 'closed');
  });
}

export function bindShellFrameController(app)
{
  if (app.shellRoot.getAttribute('data-shell-frame-bound') === 'true')
  {
    return;
  }

  app.shellRoot.setAttribute('data-shell-frame-bound', 'true');
  syncResponsiveState(app);

  app.navigationToggle?.addEventListener?.('click', () => {
    const breakpoint = syncResponsiveState(app);
    if (!isCompactBreakpoint(breakpoint))
    {
      return;
    }

    const isOpen = resolveFrameMode(app) === 'nav';
    setShellFrameMode(app, isOpen ? 'closed' : 'nav');
  });

  app.navigationDismiss?.addEventListener?.('click', () => {
    setShellFrameMode(app, 'closed');
  });

  app.compactDock?.bindFrameHandlers({
    onBrightnessToggle: () => {
      const breakpoint = syncResponsiveState(app);
      if (!isCompactBreakpoint(breakpoint))
      {
        return;
      }

      const currentMode = resolveFrameMode(app);
      setShellFrameMode(app, currentMode === 'brightness' ? 'closed' : 'brightness');
    },
    onStatusToggle: () => {
      const breakpoint = syncResponsiveState(app);
      if (!isCompactBreakpoint(breakpoint))
      {
        return;
      }

      const currentMode = resolveFrameMode(app);
      setShellFrameMode(app, currentMode === 'status' ? 'closed' : 'status');
    },
    onMenuToggle: () => {
      const breakpoint = syncResponsiveState(app);
      if (!isCompactBreakpoint(breakpoint))
      {
        return;
      }

      const isOpen = resolveFrameMode(app) === 'nav';
      setShellFrameMode(app, isOpen ? 'closed' : 'nav');
    },
    onBackdropDismiss: () => {
      setShellFrameMode(app, 'closed');
    },
    onDismiss: () => {
      setShellFrameMode(app, 'closed');
    },
  });

  app.documentRef.addEventListener?.('keydown', (event) => {
    if (event.key === 'Escape')
    {
      setShellFrameMode(app, 'closed');
    }
  });

  app.windowRef?.addEventListener?.('resize', () => {
    syncResponsiveState(app);
  });
}

export function initializeShellNavigationState(app)
{
  syncResponsiveState(app);
  clearPendingShellNavigation(app);
}