import './styles.css';
import { connectShellCompactDockHost } from './components/shellCompactDock.js';
import { connectShellGlobalLightControlsHost } from './components/shellGlobalLightControls.js';
import { connectShellNotificationsHost } from './components/shellNotifications.js';
import {
  applyShellChromeState,
  createShellChromeState,
  enqueueShellNotification,
} from './shellChromeState.js';
import { bindShellChromeEnhancement, hydrateShellChrome } from './shellChromeService.js';
import { createShellStore } from './shellStore.js';
import {
  bindNavigationEnhancement,
  bindPhoneDestinationEnhancement,
  bindShellFrameEnhancement,
  clearPendingNavigationState,
  initializeShellNavigationState,
  resolveShellBreakpoint,
  setShellFrameMode,
} from './shellNavigation.js';
import { resolvePhoneNavPlacement, resolveShellArea } from './shellRoots.js';

export { resolveShellArea } from './shellRoots.js';
export { resolvePhoneNavPlacement } from './shellRoots.js';
export {
  applyShellChromeState,
  bindNavigationEnhancement,
  bindShellChromeEnhancement,
  bindShellFrameEnhancement,
  createShellStore,
  createShellChromeState,
  enqueueShellNotification,
  hydrateShellChrome,
  resolveShellBreakpoint,
};

export function readShellContext(documentRef = document)
{
  const shellRoot = documentRef.querySelector('[data-shell-template][data-nav-root][data-current-page]');
  if (!shellRoot)
  {
    return null;
  }

  const globalLightControls = connectShellGlobalLightControlsHost(shellRoot.querySelector('[data-shell-global-light-controls]'));
  const notificationsHost = connectShellNotificationsHost(shellRoot.querySelector('[data-shell-notifications="desktop"]'), documentRef);
  const compactDock = connectShellCompactDockHost(shellRoot.querySelector('[data-shell-compact-dock]'), documentRef);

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
    notificationsHost,
    globalLightControls,
    compactDock,
    refreshTimerId: null,
    windowRef: documentRef.defaultView ?? (typeof window !== 'undefined' ? window : null),
    documentRef,
  };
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
  createShellStore(context);
  initializeShellNavigationState(context);
  bindNavigationEnhancement(context);
  bindPhoneDestinationEnhancement(context);
  bindShellFrameEnhancement(context);
  bindShellChromeEnhancement(context, setShellFrameMode);
  hydrateShellChrome(context).catch(() => {
    enqueueShellNotification(context, { level: 'error', message: 'Shell hydration failed.' });
  });
  return context;
}

if (typeof document !== 'undefined')
{
  enhanceShell(document);
}
