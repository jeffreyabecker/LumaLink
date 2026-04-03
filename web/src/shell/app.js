import { PollingManager } from '../pollingManager.js';
import { createShellStore } from './store.js';
import { ShellChromeApi } from './chromeApi.js';
import { ShellChromeCache } from './chromeCache.js';
import { ShellChromeService } from './chromeService.js';
import { connectDockHost } from './components/compactDock.js';
import { connectGlobalLightControlsHost } from './components/globalLightControls.js';
import { connectNotificationsHost } from './components/notifications.js';
import {
  bindShellDestinationNavigation,
  bindShellFrameController,
  bindShellNavigation,
  initializeShellNavigationState,
} from './components/navigationController.js';

function readPolicyValue(root, name, fallback)
{
  return root?.getAttribute?.(name) ?? fallback;
}

export class ShellApp
{
  constructor(properties)
  {
    Object.assign(this, properties);
    this.store = null;
    this.shellChromeServicePromise = null;
  }

  static fromDocument(documentRef = document)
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

    return new ShellApp({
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
    });
  }

  ensureStore()
  {
    return this.store ?? createShellStore(this);
  }

  dispatch(actionKey, payload)
  {
    return this.ensureStore().dispatch(actionKey, payload);
  }

  getStorage()
  {
    return this.windowRef?.sessionStorage ?? globalThis.sessionStorage;
  }

  async getChromeService()
  {
    this.shellChromeServicePromise ??= (async () => new ShellChromeService({
      api: await ShellChromeApi.create(),
      cache: new ShellChromeCache(this.getStorage()),
    }))();

    return this.shellChromeServicePromise;
  }

  initialize()
  {
    this.ensureStore();
    initializeShellNavigationState(this);
    bindShellNavigation(this);
    bindShellDestinationNavigation(this);
    bindShellFrameController(this);
    bindChromeEnhancement(this);
    void hydrateChrome(this);
    return this;
  }
}

export async function hydrateChrome(app)
{
  try
  {
    return await app.dispatch('hydrateChrome');
  }
  catch
  {
    return app.dispatch('hydrationFailed');
  }
}

export function bindChromeEnhancement(app)
{
  if (app.shellRoot.getAttribute('data-shell-chrome-bound') === 'true')
  {
    return;
  }

  app.shellRoot.setAttribute('data-shell-chrome-bound', 'true');

  const controlHandlers = {
    onPowerToggle: async () => {
      await app.dispatch('toggleGlobalPower');
    },
    onBrightnessCommit: async (brightness, max) => {
      await app.dispatch('commitBrightness', { brightness, max });
    },
  };

  app.globalLightControls?.bindHandlers(controlHandlers);
  app.compactDock?.bindGlobalLightHandlers(controlHandlers);
}