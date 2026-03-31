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

export function resolveShellArea(navRoot)
{
  return navRoot === 'root.settings' ? 'settings' : 'primary';
}

function setNavigationExpandedState(context, expanded)
{
  context.shellRoot.setAttribute('data-shell-nav-open', expanded ? 'true' : 'false');
  context.navigationToggle?.setAttribute('aria-expanded', expanded ? 'true' : 'false');
}

function syncResponsiveShellState(context)
{
  const breakpoint = resolveShellBreakpoint(context.windowRef);
  const shellArea = resolveShellArea(context.navRoot);
  context.shellRoot.setAttribute('data-shell-breakpoint', breakpoint);
  context.shellRoot.setAttribute('data-shell-area', shellArea);
  context.documentRef.documentElement.setAttribute('data-shell-breakpoint', breakpoint);
  context.documentRef.documentElement.setAttribute('data-shell-area', shellArea);

  if (breakpoint === 'desktop')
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

  context.navigationToggle?.addEventListener?.('click', () => {
    const breakpoint = syncResponsiveShellState(context);
    if (breakpoint === 'desktop')
    {
      return;
    }

    const isOpen = context.shellRoot.getAttribute('data-shell-nav-open') === 'true';
    setNavigationExpandedState(context, !isOpen);
  });

  context.navigationDismiss?.addEventListener?.('click', () => {
    setNavigationExpandedState(context, false);
  });

  context.documentRef.addEventListener?.('keydown', (event) => {
    if (event.key === 'Escape')
    {
      setNavigationExpandedState(context, false);
    }
  });

  context.windowRef?.addEventListener?.('resize', () => {
    syncResponsiveShellState(context);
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
  bindNavigationEnhancement(context);
  bindShellFrameEnhancement(context);
  return context;
}

if (typeof document !== 'undefined')
{
  enhanceShell(document);
}