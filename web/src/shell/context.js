import { PollingManager } from '../pollingManager.js';
import { connectDockHost } from './components/compactDock.js';
import { connectGlobalLightControlsHost } from './components/globalLightControls.js';
import { connectNotificationsHost } from './components/notifications.js';

function readPolicyValue(root, name, fallback)
{
  return root?.getAttribute?.(name) ?? fallback;
}

export function readContext(documentRef = document)
{
  const shellRoot = documentRef.querySelector('[data-shell-template][data-nav-root][data-current-page]');
  if (!shellRoot)
  {
    return null;
  }

  const windowRef = documentRef.defaultView ?? (typeof window !== 'undefined' ? window : null);

  const globalLightControls = connectGlobalLightControlsHost(shellRoot.querySelector('[data-shell-global-light-controls]'));
  const notificationsHost = connectNotificationsHost(shellRoot.querySelector('[data-shell-notifications="desktop"]'), documentRef);
  const compactDock = connectDockHost(shellRoot.querySelector('[data-shell-compact-dock]'), documentRef);

  return {
    shellRoot,
    shellTemplate: shellRoot.getAttribute('data-shell-template') ?? '',
    navRoot: shellRoot.getAttribute('data-nav-root') ?? '',
    currentPage: shellRoot.getAttribute('data-current-page') ?? '',
    pageRoot: documentRef.querySelector('[data-shell-slot="page"]'),
    shellArea: readPolicyValue(shellRoot, 'data-shell-area', 'unknown'),
    phoneNavPlacement: readPolicyValue(shellRoot, 'data-shell-phone-nav-placement', 'none'),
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
    pollingManager: new PollingManager(windowRef),
    windowRef,
    documentRef,
  };
}