import test from 'node:test';
import assert from 'node:assert/strict';

import {
  applyShellChromeState,
  bindNavigationEnhancement,
  bindShellChromeEnhancement,
  bindShellFrameEnhancement,
  createShellChromeState,
  enhanceShell,
  enqueueShellNotification,
  hydrateShellChrome,
  resolvePhoneNavPlacement,
  resolveShellArea,
  resolveShellBreakpoint,
} from '../src/shellRuntime.js';
import { ActionDispatchEvent } from '../src/stateManager.js';


function createDocumentStub()
{
  const createClassList = (initial = []) => ({
    state: new Set(initial),
    toggle(name, enabled)
    {
      if (enabled)
      {
        this.state.add(name);
      }
      else
      {
        this.state.delete(name);
      }
    }
  });

  const createSelectableLink = (attributeName, value, initialClasses = []) => ({
    [attributeName]: value,
    focused: false,
    classList: createClassList(initialClasses),
    getAttribute(name)
    {
      if (name === attributeName)
      {
        return this[attributeName];
      }

      return this[name] ?? null;
    },
    setAttribute(name, valueToSet)
    {
      this[name] = valueToSet;
    },
    removeAttribute(name)
    {
      delete this[name];
    },
    focus()
    {
      this.focused = true;
    }
  });

  const createInteractiveNode = (attrs = {}, classNames = []) => ({
    attrs: { ...attrs },
    listeners: {},
    classList: createClassList(classNames),
    textContent: '',
    disabled: false,
    getAttribute(name)
    {
      return this.attrs[name] ?? null;
    },
    setAttribute(name, value)
    {
      this.attrs[name] = value;
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
      delete this[name];
    },
    addEventListener(name, handler)
    {
      this.listeners[name] = handler;
    }
  });

  const makeTextNode = () => ({
    textContent: '',
    attrs: {},
    setAttribute(name, value)
    {
      this.attrs[name] = value;
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
      delete this[name];
    }
  });

  const currentLink = createSelectableLink('data-nav-id', 'home.overview');
  const otherLink = createSelectableLink('data-nav-id', 'settings.outputs', ['is-current']);
  const phoneHomeLink = createSelectableLink('data-shell-destination-id', 'home');
  const phoneEffectsLink = createSelectableLink('data-shell-destination-id', 'effects');
  const morePalettesLink = createSelectableLink('data-shell-destination-id', 'palettes');
  const moreSettingsLink = createSelectableLink('data-shell-destination-id', 'settings');
  const dockPanelBrightness = createInteractiveNode({ 'data-shell-dock-panel': 'brightness', hidden: 'hidden' });
  const dockPanelStatus = createInteractiveNode({ 'data-shell-dock-panel': 'status', hidden: 'hidden' });
  const dockPanelMenu = createInteractiveNode({ 'data-shell-dock-panel': 'menu', hidden: 'hidden' });

  const navigationRoot = {
    attrs: {},
    listeners: {},
    querySelectorAll()
    {
      return [currentLink, otherLink];
    },
    getAttribute(name)
    {
      return this.attrs[name] ?? null;
    },
    setAttribute(name, value)
    {
      this.attrs[name] = value;
    },
    addEventListener(name, handler)
    {
      this.listeners[name] = handler;
    }
  };

  const navigationToggle = createInteractiveNode({ 'aria-expanded': 'false' });

  const navigationDismiss = createInteractiveNode();
  const phoneNav = {
    listeners: {},
    addEventListener(name, handler)
    {
      this.listeners[name] = handler;
    },
    querySelectorAll()
    {
      return [];
    }
  };
  const dockPowerToggle = createInteractiveNode();
  const dockPowerLabel = makeTextNode();
  const dockBrightnessToggle = createInteractiveNode({ 'aria-expanded': 'false' });
  const dockBrightnessValue = makeTextNode();
  const dockBrightnessInput = createInteractiveNode();
  dockBrightnessInput.value = '0';
  dockBrightnessInput.min = '0';
  dockBrightnessInput.max = '255';
  dockBrightnessInput.disabled = true;
  const dockBrightnessPanelValue = makeTextNode();
  const dockStatusToggle = createInteractiveNode({ 'aria-expanded': 'false' });
  const dockStatusValue = makeTextNode();
  const dockPanelLabel = makeTextNode();
  const dockPanelTitle = makeTextNode();
  const dockStatusSummary = makeTextNode();
  const dockConnectionState = makeTextNode();
  const dockRuntimeHealth = makeTextNode();
  const dockControlAuthority = makeTextNode();
  const dockNotificationsList = {
    attrs: {},
    items: [],
    setAttribute(name, value)
    {
      this.attrs[name] = value;
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
      delete this[name];
    }
  };
  const compactNotificationsHost = {
    attrs: {},
    querySelector(selector)
    {
      if (selector === '[data-shell-notifications-list]')
      {
        return dockNotificationsList;
      }

      return null;
    },
    setAttribute(name, value)
    {
      this.attrs[name] = value;
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
      delete this[name];
    }
  };
  const phoneMoreToggle = createInteractiveNode({ 'aria-expanded': 'false' });
  const phoneMoreBackdrop = createInteractiveNode();
  const phoneMoreDismiss = createInteractiveNode();
  const phoneMoreSurface = {
    attrs: {},
    listeners: {},
    hidden: 'hidden',
    querySelectorAll()
    {
      return [morePalettesLink, moreSettingsLink];
    },
    setAttribute(name, value)
    {
      this.attrs[name] = value;
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
      delete this[name];
    },
    addEventListener(name, handler)
    {
      this.listeners[name] = handler;
    }
  };

  const notificationsList = {
    attrs: {},
    items: [],
    setAttribute(name, value)
    {
      this.attrs[name] = value;
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
      delete this[name];
    }
  };
  const desktopNotificationsHost = {
    attrs: {},
    querySelector(selector)
    {
      if (selector === '[data-shell-notifications-list]')
      {
        return notificationsList;
      }

      return null;
    },
    setAttribute(name, value)
    {
      this.attrs[name] = value;
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
      delete this[name];
    }
  };

  const shellNodes = {
    statusGroup: makeTextNode(),
    compactSummary: makeTextNode(),
    connectionState: makeTextNode(),
    runtimeHealth: makeTextNode(),
    controlAuthority: makeTextNode(),
    dockPowerToggle,
    dockPowerLabel,
    dockBrightnessToggle,
    dockBrightnessValue,
    dockBrightnessInput,
    dockBrightnessPanelValue,
    dockStatusToggle,
    dockStatusValue,
    dockPanelLabel,
    dockPanelTitle,
    dockStatusSummary,
    dockConnectionState,
    dockRuntimeHealth,
    dockControlAuthority,
    dockNotificationsList,
    notificationsRegion: desktopNotificationsHost,
    notificationsList,
    powerToggleLabel: makeTextNode(),
    powerToggle: {
      attrs: {},
      listeners: {},
      textContent: '',
      disabled: false,
      setAttribute(name, value)
      {
        this.attrs[name] = value;
        this[name] = value;
      },
      removeAttribute(name)
      {
        delete this.attrs[name];
        delete this[name];
      },
      addEventListener(name, handler)
      {
        this.listeners[name] = handler;
      }
    },
    brightnessInput: {
      attrs: {},
      listeners: {},
      value: '0',
      min: '0',
      max: '255',
      disabled: true,
      setAttribute(name, value)
      {
        this.attrs[name] = value;
        this[name] = value;
      },
      removeAttribute(name)
      {
        delete this.attrs[name];
        delete this[name];
      },
      addEventListener(name, handler)
      {
        this.listeners[name] = handler;
      }
    },
    brightnessValue: makeTextNode(),
  };

  const globalLightControlsHost = {
    querySelector(selector)
    {
      if (selector === '[data-shell-power-toggle]')
      {
        return shellNodes.powerToggle;
      }
      if (selector === '[data-shell-power-toggle-label]')
      {
        return shellNodes.powerToggleLabel;
      }
      if (selector === '[data-shell-brightness-input]')
      {
        return shellNodes.brightnessInput;
      }
      if (selector === '[data-shell-brightness-value]')
      {
        return shellNodes.brightnessValue;
      }

      return null;
    }
  };

  const compactDockHost = {
    querySelector(selector)
    {
      if (selector === '[data-shell-phone-nav]')
      {
        return phoneNav;
      }
      if (selector === '[data-shell-dock-brightness-toggle]')
      {
        return shellNodes.dockBrightnessToggle;
      }
      if (selector === '[data-shell-dock-status-toggle]')
      {
        return shellNodes.dockStatusToggle;
      }
      if (selector === '[data-shell-dock-status-value]')
      {
        return shellNodes.dockStatusValue;
      }
      if (selector === '[data-shell-dock-status-summary]')
      {
        return shellNodes.dockStatusSummary;
      }
      if (selector === '[data-shell-dock-connection-state]')
      {
        return shellNodes.dockConnectionState;
      }
      if (selector === '[data-shell-dock-runtime-health]')
      {
        return shellNodes.dockRuntimeHealth;
      }
      if (selector === '[data-shell-dock-control-authority]')
      {
        return shellNodes.dockControlAuthority;
      }
      if (selector === '[data-shell-more-toggle]')
      {
        return phoneMoreToggle;
      }
      if (selector === '[data-shell-more-backdrop]')
      {
        return phoneMoreBackdrop;
      }
      if (selector === '[data-shell-phone-more-surface]')
      {
        return phoneMoreSurface;
      }
      if (selector === '[data-shell-more-dismiss]')
      {
        return phoneMoreDismiss;
      }
      if (selector === '[data-shell-dock-panel-title]')
      {
        return shellNodes.dockPanelTitle;
      }
      if (selector === '[data-shell-notifications="compact"]')
      {
        return compactNotificationsHost;
      }
      if (selector === '[data-shell-dock-power-toggle]')
      {
        return shellNodes.dockPowerToggle;
      }
      if (selector === '[data-shell-dock-power-label]')
      {
        return shellNodes.dockPowerLabel;
      }
      if (selector === '[data-shell-dock-brightness-input]')
      {
        return shellNodes.dockBrightnessInput;
      }
      if (selector === '[data-shell-dock-brightness-value]')
      {
        return shellNodes.dockBrightnessValue;
      }
      if (selector === '[data-shell-dock-brightness-panel-value]')
      {
        return shellNodes.dockBrightnessPanelValue;
      }

      return null;
    },
    querySelectorAll(selector)
    {
      if (selector === '[data-shell-dock-panel]')
      {
        return [dockPanelBrightness, dockPanelStatus, dockPanelMenu];
      }

      return [];
    }
  };

  const shellRoot = {
    attrs: {
      'data-shell-template': 'app-shell',
      'data-nav-root': 'root.home',
      'data-current-page': 'home.overview',
      'data-shell-destination-id': 'home',
      'data-shell-page-title': 'PicoLED Home',
      'data-shell-nav-root-label': 'Home',
    },
    getAttribute(name)
    {
      return this.attrs[name] ?? null;
    },
    setAttribute(name, value)
    {
      this.attrs[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
    },
    querySelectorAll(selector)
    {
      if (selector === '[data-shell-dock-panel]')
      {
        return [dockPanelBrightness, dockPanelStatus, dockPanelMenu];
      }

      return [];
    },
    querySelector(selector)
    {
      if (selector === '[data-shell-navigation]')
      {
        return navigationRoot;
      }
      if (selector === '[data-shell-nav-frame]')
      {
        return { nodeName: 'DIV' };
      }
      if (selector === '[data-shell-nav-toggle]')
      {
        return navigationToggle;
      }
      if (selector === '[data-shell-nav-dismiss]')
      {
        return navigationDismiss;
      }
      if (selector === '[data-shell-status-group]')
      {
        return shellNodes.statusGroup;
      }
      if (selector === '[data-shell-compact-summary]')
      {
        return shellNodes.compactSummary;
      }
      if (selector === '[data-shell-connection-state]')
      {
        return shellNodes.connectionState;
      }
      if (selector === '[data-shell-runtime-health]')
      {
        return shellNodes.runtimeHealth;
      }
      if (selector === '[data-shell-control-authority]')
      {
        return shellNodes.controlAuthority;
      }
      if (selector === '[data-shell-global-light-controls]')
      {
        return globalLightControlsHost;
      }
      if (selector === '[data-shell-notifications="desktop"]')
      {
        return desktopNotificationsHost;
      }
      if (selector === '[data-shell-compact-dock]')
      {
        return compactDockHost;
      }
      if (selector === '[data-shell-power-toggle]')
      {
        return shellNodes.powerToggle;
      }
      if (selector === '[data-shell-dock-power-toggle]')
      {
        return shellNodes.dockPowerToggle;
      }
      if (selector === '[data-shell-dock-power-label]')
      {
        return shellNodes.dockPowerLabel;
      }
      if (selector === '[data-shell-power-toggle-label]')
      {
        return shellNodes.powerToggleLabel;
      }
      if (selector === '[data-shell-dock-brightness-toggle]')
      {
        return shellNodes.dockBrightnessToggle;
      }
      if (selector === '[data-shell-dock-brightness-value]')
      {
        return shellNodes.dockBrightnessValue;
      }
      if (selector === '[data-shell-dock-brightness-input]')
      {
        return shellNodes.dockBrightnessInput;
      }
      if (selector === '[data-shell-dock-brightness-panel-value]')
      {
        return shellNodes.dockBrightnessPanelValue;
      }
      if (selector === '[data-shell-dock-status-toggle]')
      {
        return shellNodes.dockStatusToggle;
      }
      if (selector === '[data-shell-dock-status-value]')
      {
        return shellNodes.dockStatusValue;
      }
      if (selector === '[data-shell-dock-panel-label]')
      {
        return shellNodes.dockPanelLabel;
      }
      if (selector === '[data-shell-dock-panel-title]')
      {
        return shellNodes.dockPanelTitle;
      }
      if (selector === '[data-shell-dock-status-summary]')
      {
        return shellNodes.dockStatusSummary;
      }
      if (selector === '[data-shell-dock-connection-state]')
      {
        return shellNodes.dockConnectionState;
      }
      if (selector === '[data-shell-dock-runtime-health]')
      {
        return shellNodes.dockRuntimeHealth;
      }
      if (selector === '[data-shell-dock-control-authority]')
      {
        return shellNodes.dockControlAuthority;
      }
      if (selector === '[data-shell-dock-notifications-list]')
      {
        return shellNodes.dockNotificationsList;
      }
      if (selector === '[data-shell-brightness-input]')
      {
        return shellNodes.brightnessInput;
      }
      if (selector === '[data-shell-brightness-value]')
      {
        return shellNodes.brightnessValue;
      }
      if (selector === '[data-shell-phone-nav]')
      {
        return phoneNav;
      }
      if (selector === '[data-shell-more-toggle]')
      {
        return phoneMoreToggle;
      }
      if (selector === '[data-shell-more-backdrop]')
      {
        return phoneMoreBackdrop;
      }
      if (selector === '[data-shell-phone-more-surface]')
      {
        return phoneMoreSurface;
      }
      if (selector === '[data-shell-more-dismiss]')
      {
        return phoneMoreDismiss;
      }

      return null;
    }
  };

  const pageRoot = {
    attrs: {},
    setAttribute(name, value)
    {
      this.attrs[name] = value;
      this[name] = value;
    },
    removeAttribute(name)
    {
      delete this.attrs[name];
      delete this[name];
    }
  };

  const documentElement = {
    attrs: {},
    setAttribute(name, value)
    {
      this.attrs[name] = value;
    }
  };

  return {
    currentLink,
    otherLink,
    navigationRoot,
    navigationToggle,
    navigationDismiss,
    phoneNav,
    phoneMoreToggle,
    phoneMoreBackdrop,
    phoneMoreDismiss,
    phoneMoreSurface,
    phoneHomeLink,
    phoneEffectsLink,
    morePalettesLink,
    moreSettingsLink,
    shellRoot,
    dockPanelBrightness,
    dockPanelStatus,
    dockPanelMenu,
    shellNodes,
    document: {
      listeners: {},
      defaultView: {
        innerWidth: 1280,
        location: {
          hostname: 'picoled.local',
          protocol: 'http:'
        },
        nextTimerId: 1,
        listeners: {},
        addEventListener(name, handler)
        {
          this.listeners[name] = handler;
        },
        setInterval(handler, intervalMs)
        {
          this.intervalHandler = handler;
          this.intervalMs = intervalMs;
          return this.nextTimerId++;
        }
      },
      documentElement,
      addEventListener(name, handler)
      {
        this.listeners[name] = handler;
      },
      querySelector(selector)
      {
        if (selector === '[data-shell-template][data-nav-root][data-current-page]')
        {
          return shellRoot;
        }
        if (selector === '[data-shell-slot="page"]')
        {
          return pageRoot;
        }
        return null;
      }
    }
  };
}


test('enhanceShell reads baked shell context and refines nav state', () => {
  const { document, currentLink, otherLink, navigationRoot, navigationToggle, phoneHomeLink } = createDocumentStub();
  const context = enhanceShell(document);

  assert.equal(context?.currentPage, 'home.overview');
  assert.equal(context?.shellTemplate, 'app-shell');
  assert.ok(context?.shellStore);
  assert.equal(currentLink['aria-current'], 'page');
  assert.equal(otherLink['aria-current'], undefined);
  assert.equal(otherLink.classList.state.has('is-current'), false);
  assert.equal(document.documentElement.attrs['data-current-page'], 'home.overview');
  assert.equal(navigationRoot.attrs['data-shell-navigation-bound'], 'true');
  assert.equal(context.shellRoot.attrs['data-shell-breakpoint'], 'desktop');
  assert.equal(context.shellRoot.attrs['data-shell-status-density'], 'full');
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'closed');
  assert.equal(context.shellStore.state.breakpoint, 'desktop');
  assert.equal(navigationToggle.attrs['aria-expanded'], 'false');
  assert.equal(phoneHomeLink['aria-current'], undefined);
});


test('shell store emits typed dispatch events for shell subscribers', () => {
  const { document } = createDocumentStub();
  const context = enhanceShell(document);
  let receivedEvent = null;
  context.shellStore.addListener((event) => {
    if (event.actionKey === 'applyChromeState')
    {
      receivedEvent = event;
    }
  });

  applyShellChromeState(context, {
    connectionLabel: 'Connected',
    connectionTone: 'success',
  });

  assert.ok(receivedEvent instanceof ActionDispatchEvent);
  assert.equal(receivedEvent?.actionKey, 'applyChromeState');
  assert.equal(receivedEvent?.payload?.connectionLabel, 'Connected');
  assert.equal(context.shellStore.state.connectionLabel, 'Connected');
});


test('bindNavigationEnhancement marks pending navigation for other pages', () => {
  const { document, navigationRoot, otherLink } = createDocumentStub();
  const context = enhanceShell(document);
  bindNavigationEnhancement(context);

  let prevented = false;
  navigationRoot.listeners.click({
    target: {
      closest()
      {
        return otherLink;
      }
    },
    preventDefault()
    {
      prevented = true;
    }
  });

  assert.equal(prevented, false);
  assert.equal(context.shellRoot.attrs['data-shell-nav-pending'], 'settings.outputs');
  assert.equal(context.pageRoot['aria-busy'], 'true');
  assert.equal(otherLink.classList.state.has('is-pending'), true);
});


test('bindNavigationEnhancement prevents redundant same-page navigation', () => {
  const { document, navigationRoot, currentLink } = createDocumentStub();
  const context = enhanceShell(document);

  let prevented = false;
  navigationRoot.listeners.click({
    target: {
      closest()
      {
        return currentLink;
      }
    },
    preventDefault()
    {
      prevented = true;
    }
  });

  assert.equal(prevented, true);
  assert.equal(currentLink.focused, true);
  assert.equal(context.shellRoot.attrs['data-shell-nav-pending'], undefined);
});


test('resolveShellBreakpoint returns desktop tablet and phone bands', () => {
  assert.equal(resolveShellBreakpoint({ innerWidth: 1440 }), 'desktop');
  assert.equal(resolveShellBreakpoint({ innerWidth: 960 }), 'tablet');
  assert.equal(resolveShellBreakpoint({ innerWidth: 640 }), 'phone');
});


test('resolveShellArea returns primary and settings areas', () => {
  assert.equal(resolveShellArea('root.home'), 'primary');
  assert.equal(resolveShellArea('root.settings'), 'settings');
  assert.equal(resolveShellArea('root.unknown'), 'unknown');
});


test('resolvePhoneNavPlacement returns bottom more and none placements', () => {
  assert.equal(resolvePhoneNavPlacement('root.home'), 'bottom');
  assert.equal(resolvePhoneNavPlacement('root.settings'), 'more');
  assert.equal(resolvePhoneNavPlacement('root.unknown'), 'none');
});


test('createShellChromeState derives initial shell chrome projection from shell context', () => {
  const { document } = createDocumentStub();
  const context = enhanceShell(document);
  const state = createShellChromeState(context);

  assert.equal(state.connectionLabel, 'Connecting');
});


test('applyShellChromeState updates shell header and control strip nodes', () => {
  const { document, shellNodes } = createDocumentStub();
  const context = enhanceShell(document);

  applyShellChromeState(context, {
    connectionLabel: 'Connected',
    connectionTone: 'success',
    runtimeLabel: 'Runtime ready',
    runtimeTone: 'success',
    power: 'on',
    brightness: 128,
    brightnessMin: 0,
    brightnessMax: 255,
    brightnessEnabled: true,
  });

  assert.equal(shellNodes.connectionState.textContent, 'Connected');
  assert.equal(shellNodes.connectionState.attrs['data-tone'], 'success');
  assert.equal(shellNodes.runtimeHealth.textContent, 'Runtime ready');
  assert.equal(shellNodes.controlAuthority.textContent, 'Local control active');
  assert.equal(shellNodes.controlAuthority.attrs['data-tone'], 'success');
  assert.equal(shellNodes.connectionState.hidden, 'hidden');
  assert.equal(shellNodes.runtimeHealth.hidden, 'hidden');
  assert.equal(shellNodes.controlAuthority.hidden, 'hidden');
  assert.equal(shellNodes.statusGroup.hidden, undefined);
  assert.equal(context.shellRoot.attrs['data-shell-status-level'], 'healthy');
  assert.equal(context.shellRoot.attrs['data-shell-has-status-summary'], 'true');
  assert.equal(shellNodes.powerToggleLabel.textContent, 'On');
  assert.equal(shellNodes.dockPowerLabel.textContent, 'On');
  assert.equal(shellNodes.powerToggle.attrs['data-power'], 'on');
  assert.equal(shellNodes.dockPowerToggle.attrs['data-power'], 'on');
  assert.equal(shellNodes.powerToggle.attrs['aria-label'], 'Turn off global power');
  assert.equal(shellNodes.powerToggle.attrs.title, 'Turn off global power');
  assert.equal(shellNodes.dockPowerToggle.attrs.title, 'Turn off global power');
  assert.equal(shellNodes.brightnessInput.disabled, false);
  assert.equal(shellNodes.dockBrightnessInput.disabled, false);
  assert.equal(shellNodes.brightnessInput.value, '128');
  assert.equal(shellNodes.dockBrightnessInput.value, '128');
  assert.equal(shellNodes.brightnessValue.textContent, '50%');
  assert.equal(shellNodes.dockBrightnessValue.textContent, '50%');
  assert.equal(shellNodes.dockBrightnessToggle.attrs.title, 'Brightness 50%');
  assert.equal(shellNodes.dockStatusToggle.attrs.title, 'Status: Ready · Power on · 50%');
  assert.equal(shellNodes.compactSummary.hidden, 'hidden');
});


test('applyShellChromeState exposes a compact shell summary on phone breakpoints', () => {
  const { document, shellNodes } = createDocumentStub();
  document.defaultView.innerWidth = 640;

  const context = enhanceShell(document);
  applyShellChromeState(context, {
    connectionLabel: 'Connected',
    connectionTone: 'success',
    runtimeLabel: 'Runtime ready',
    runtimeTone: 'success',
    power: 'on',
    brightness: 128,
    brightnessMax: 255,
  });

  assert.equal(shellNodes.compactSummary.hidden, 'hidden');
  assert.match(shellNodes.compactSummary.textContent, /Connected/);
  assert.match(shellNodes.compactSummary.textContent, /On 50%/);
  assert.equal(shellNodes.statusGroup.hidden, 'hidden');
  assert.equal(context.shellRoot.attrs['data-shell-has-status-summary'], 'false');
});


test('applyShellChromeState marks dock status toggle when shell status is degraded', () => {
  const { document, shellNodes } = createDocumentStub();
  const context = enhanceShell(document);

  applyShellChromeState(context, {
    connectionLabel: 'Disconnected',
    connectionTone: 'danger',
    runtimeLabel: 'Runtime faulted',
    runtimeTone: 'danger',
  });

  assert.equal(shellNodes.dockStatusToggle.attrs['data-status-level'], 'critical');
  assert.equal(shellNodes.dockStatusToggle.attrs['data-status-alert'], 'true');
  assert.equal(shellNodes.dockStatusValue.textContent, 'Alert');
});


test('applyShellChromeState expands shell status pills for degraded state', () => {
  const { document, shellNodes } = createDocumentStub();
  const context = enhanceShell(document);

  applyShellChromeState(context, {
    connectionLabel: 'Stale',
    connectionTone: 'warning',
    runtimeLabel: 'Runtime degraded',
    runtimeTone: 'warning',
    overrideVisible: true,
    overrideTone: 'warning',
    overrideSummary: 'Shell state may be stale',
  });

  assert.equal(shellNodes.connectionState.hidden, undefined);
  assert.equal(shellNodes.runtimeHealth.hidden, undefined);
  assert.equal(shellNodes.controlAuthority.hidden, undefined);
  assert.equal(context.shellRoot.attrs['data-shell-status-level'], 'warning');
});


test('enqueueShellNotification keeps a bounded shell notification list', () => {
  const { document, shellNodes } = createDocumentStub();
  const context = enhanceShell(document);

  applyShellChromeState(context, createShellChromeState(context));
  enqueueShellNotification(context, { level: 'info', message: 'One' });
  enqueueShellNotification(context, { level: 'info', message: 'Two' });

  assert.equal(shellNodes.notificationsList.items.length, 2);
  assert.equal(shellNodes.dockNotificationsList.items.length, 2);
  assert.equal(shellNodes.notificationsRegion.attrs.hidden, undefined);
});


test('applyShellChromeState collapses empty shell notifications', () => {
  const { document, shellNodes } = createDocumentStub();
  const context = enhanceShell(document);

  applyShellChromeState(context, createShellChromeState(context));

  assert.equal(shellNodes.notificationsRegion.hidden, 'hidden');
});


test('applyShellChromeState shows the shell override banner when control status is degraded', () => {
  const { document, shellNodes } = createDocumentStub();
  const context = enhanceShell(document);

  applyShellChromeState(context, {
    overrideVisible: true,
    overrideTone: 'warning',
    overrideSummary: 'Shell state may be stale',
  });

  assert.equal(shellNodes.controlAuthority.textContent, 'Shell state may be stale');
  assert.equal(shellNodes.controlAuthority.attrs['data-tone'], 'warning');
});


test('bindShellChromeEnhancement binds shell-owned control handlers', () => {
  const { document, shellNodes } = createDocumentStub();
  const context = enhanceShell(document);

  bindShellChromeEnhancement(context);

  assert.equal(typeof shellNodes.powerToggle.listeners.click, 'function');
  assert.equal(typeof shellNodes.dockPowerToggle.listeners.click, 'function');
  assert.equal(typeof shellNodes.brightnessInput.listeners.input, 'function');
  assert.equal(typeof shellNodes.brightnessInput.listeners.change, 'function');
  assert.equal(typeof shellNodes.dockBrightnessInput.listeners.input, 'function');
  assert.equal(typeof shellNodes.dockBrightnessInput.listeners.change, 'function');
});


test('hydrateShellChrome applies fetched runtime and global light state', async () => {
  const originalFetch = global.fetch;
  global.fetch = async (url) => {
    if (String(url).endsWith('/system/runtime'))
    {
      return {
        ok: true,
        status: 200,
        json: async () => ({ lifecycleState: 'Running', ready: true, degraded: false, degradedReasons: [] })
      };
    }

    return {
      ok: true,
      status: 200,
      json: async () => ({ power: 'on', brightness: 64, brightnessRange: { min: 0, max: 255 } })
    };
  };

  try
  {
    const { document, shellNodes } = createDocumentStub();
    const context = enhanceShell(document);
    await hydrateShellChrome(context);

    assert.equal(shellNodes.connectionState.textContent, 'Connected');
    assert.equal(shellNodes.runtimeHealth.textContent, 'Runtime ready');
    assert.equal(shellNodes.powerToggle.attrs['data-power'], 'on');
    assert.equal(shellNodes.brightnessValue.textContent, '25%');
    assert.equal(context.refreshTimerId, 1);
    assert.equal(document.defaultView.intervalMs, 15000);
  }
  finally
  {
    global.fetch = originalFetch;
  }
});


test('bindShellFrameEnhancement toggles navigation on phone layouts', () => {
  const { document, navigationToggle, navigationDismiss } = createDocumentStub();
  document.defaultView.innerWidth = 640;

  const context = enhanceShell(document);
  bindShellFrameEnhancement(context);

  navigationToggle.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'nav');
  assert.equal(navigationToggle.attrs['aria-expanded'], 'true');

  navigationDismiss.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'closed');
  assert.equal(navigationToggle.attrs['aria-expanded'], 'false');
});


test('bindShellFrameEnhancement routes the phone menu button to the navigation drawer', () => {
  const { document, phoneMoreToggle, navigationToggle } = createDocumentStub();
  document.defaultView.innerWidth = 640;

  const context = enhanceShell(document);
  bindShellFrameEnhancement(context);

  phoneMoreToggle.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'nav');
  assert.equal(phoneMoreToggle.attrs['aria-expanded'], 'true');
  assert.equal(navigationToggle.attrs['aria-expanded'], 'true');

  phoneMoreToggle.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'closed');
  assert.equal(phoneMoreToggle.attrs['aria-expanded'], 'false');
});


test('menu destination clicks prevent redundant navigation for the current destination', () => {
  const { document, phoneMoreSurface, moreSettingsLink, shellRoot } = createDocumentStub();
  shellRoot.setAttribute('data-shell-destination-id', 'settings');
  const context = enhanceShell(document);

  let prevented = false;
  phoneMoreSurface.listeners.click({
    target: {
      closest()
      {
        return moreSettingsLink;
      }
    },
    preventDefault()
    {
      prevented = true;
    }
  });

  assert.equal(prevented, true);
  assert.equal(moreSettingsLink.focused, true);
});


test('bindShellFrameEnhancement toggles brightness and status dock panels on compact breakpoints', () => {
  const { document, shellNodes, dockPanelBrightness, dockPanelStatus, phoneMoreSurface } = createDocumentStub();
  document.defaultView.innerWidth = 640;

  const context = enhanceShell(document);
  bindShellFrameEnhancement(context);

  shellNodes.dockBrightnessToggle.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'brightness');
  assert.equal(dockPanelBrightness.hidden, undefined);
  assert.equal(phoneMoreSurface.hidden, undefined);

  shellNodes.dockStatusToggle.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'status');
  assert.equal(dockPanelStatus.hidden, undefined);
  assert.equal(phoneMoreSurface.hidden, undefined);
});


test('bindShellFrameEnhancement opens the brightness dock panel at tablet-sized compact breakpoints', () => {
  const { document, shellNodes, dockPanelBrightness, phoneMoreSurface } = createDocumentStub();
  document.defaultView.innerWidth = 960;

  const context = enhanceShell(document);
  bindShellFrameEnhancement(context);

  shellNodes.dockBrightnessToggle.listeners.click();

  assert.equal(context.shellRoot.attrs['data-shell-breakpoint'], 'tablet');
  assert.equal(context.shellRoot.attrs['data-shell-status-density'], 'compact');
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'brightness');
  assert.equal(dockPanelBrightness.hidden, undefined);
  assert.equal(phoneMoreSurface.hidden, undefined);
});


test('bindShellFrameEnhancement closes constrained navigation on escape and resize', () => {
  const { document, navigationToggle, phoneMoreToggle } = createDocumentStub();
  document.defaultView.innerWidth = 640;

  const context = enhanceShell(document);
  navigationToggle.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'nav');
  phoneMoreToggle.listeners.click();
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'closed');

  document.listeners.keydown({ key: 'Escape' });
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'closed');

  document.defaultView.innerWidth = 1320;
  document.defaultView.listeners.resize();
  assert.equal(context.shellRoot.attrs['data-shell-breakpoint'], 'desktop');
  assert.equal(context.shellRoot.attrs['data-shell-frame-mode'], 'closed');
  assert.equal(context.shellRoot.attrs['data-shell-status-density'], 'full');
});


test('enhanceShell stamps shell area for settings pages', () => {
  const { document } = createDocumentStub();
  document.querySelector = (selector) => {
    if (selector === '[data-shell-template][data-nav-root][data-current-page]')
    {
      return {
        attrs: {
          'data-shell-template': 'app-shell',
          'data-nav-root': 'root.settings',
          'data-current-page': 'settings.overview',
        },
        getAttribute(name)
        {
          return this.attrs[name] ?? null;
        },
        setAttribute(name, value)
        {
          this.attrs[name] = value;
        },
        removeAttribute(name)
        {
          delete this.attrs[name];
        },
        querySelector(selectorValue)
        {
          if (selectorValue === '[data-shell-navigation]')
          {
            return {
              attrs: {},
              listeners: {},
              querySelectorAll()
              {
                return [];
              },
              getAttribute(name)
              {
                return this.attrs[name] ?? null;
              },
              setAttribute(name, value)
              {
                this.attrs[name] = value;
              },
              addEventListener(name, handler)
              {
                this.listeners[name] = handler;
              }
            };
          }
          if (selectorValue === '[data-shell-nav-toggle]')
          {
            return {
              attrs: {},
              listeners: {},
              setAttribute(name, value)
              {
                this.attrs[name] = value;
              },
              addEventListener(name, handler)
              {
                this.listeners[name] = handler;
              }
            };
          }
          if (selectorValue === '[data-shell-nav-dismiss]')
          {
            return {
              listeners: {},
              addEventListener(name, handler)
              {
                this.listeners[name] = handler;
              }
            };
          }
          if (selectorValue === '[data-shell-nav-frame]')
          {
            return { nodeName: 'DIV' };
          }

          return null;
        }
      };
    }

    if (selector === '[data-shell-slot="page"]')
    {
      return {
        attrs: {},
        setAttribute(name, value)
        {
          this.attrs[name] = value;
        },
        removeAttribute(name)
        {
          delete this.attrs[name];
        }
      };
    }

    return null;
  };

  const context = enhanceShell(document);
  assert.equal(context?.shellRoot.attrs['data-shell-area'], 'settings');
  assert.equal(context?.shellRoot.attrs['data-shell-phone-nav-placement'], 'more');
  assert.equal(document.documentElement.attrs['data-shell-area'], 'settings');
  assert.equal(document.documentElement.attrs['data-shell-phone-nav-placement'], 'more');
});