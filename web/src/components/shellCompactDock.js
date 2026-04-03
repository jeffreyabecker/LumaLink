import {
  applyGlobalLightProjectionToTarget,
  bindGlobalLightTarget,
  createGlobalLightControlTarget,
} from './shellGlobalLightControls.js';
import { connectShellNotificationsHost } from './shellNotifications.js';

const ShellCompactDockElementBase = globalThis.HTMLElement ?? class {};

function setElementText(element, value)
{
  if (!element)
  {
    return;
  }

  element.textContent = value;
}

function setHidden(element, hidden)
{
  if (!element)
  {
    return;
  }

  if (hidden)
  {
    element.setAttribute?.('hidden', 'hidden');
    return;
  }

  element.removeAttribute?.('hidden');
}

function setTone(element, tone)
{
  element?.setAttribute?.('data-tone', tone);
}

function resolvePanelTitle(mode)
{
  if (mode === 'brightness')
  {
    return 'Brightness';
  }

  if (mode === 'status')
  {
    return 'Status';
  }

  return 'Menu';
}

export function connectShellCompactDockHost(host, documentRef = globalThis.document)
{
  if (!host)
  {
    return null;
  }

  if (!host.compactDockState)
  {
    host.compactDockState = {
      phoneNav: host.querySelector?.('[data-shell-phone-nav]') ?? null,
      brightnessToggle: host.querySelector?.('[data-shell-dock-brightness-toggle]') ?? null,
      statusToggle: host.querySelector?.('[data-shell-dock-status-toggle]') ?? null,
      statusValue: host.querySelector?.('[data-shell-dock-status-value]') ?? null,
      statusSummary: host.querySelector?.('[data-shell-dock-status-summary]') ?? null,
      connectionState: host.querySelector?.('[data-shell-dock-connection-state]') ?? null,
      runtimeHealth: host.querySelector?.('[data-shell-dock-runtime-health]') ?? null,
      controlAuthority: host.querySelector?.('[data-shell-dock-control-authority]') ?? null,
      moreToggle: host.querySelector?.('[data-shell-more-toggle]') ?? null,
      backdrop: host.querySelector?.('[data-shell-more-backdrop]') ?? null,
      surface: host.querySelector?.('[data-shell-phone-more-surface]') ?? null,
      dismiss: host.querySelector?.('[data-shell-more-dismiss]') ?? null,
      panelTitle: host.querySelector?.('[data-shell-dock-panel-title]') ?? null,
      dockPanels: Array.from(host.querySelectorAll?.('[data-shell-dock-panel]') ?? []),
      notificationsHost: connectShellNotificationsHost(host.querySelector?.('[data-shell-notifications="compact"]') ?? null, documentRef),
      globalLightTarget: createGlobalLightControlTarget(host, {
        powerToggleSelector: '[data-shell-dock-power-toggle]',
        powerLabelSelector: '[data-shell-dock-power-label]',
        brightnessInputSelector: '[data-shell-dock-brightness-input]',
        brightnessValueSelectors: ['[data-shell-dock-brightness-value]', '[data-shell-dock-brightness-panel-value]'],
        brightnessTitleSelectors: ['[data-shell-dock-brightness-toggle]'],
      }),
    };
  }

  if (typeof host.setFrameMode !== 'function')
  {
    host.setFrameMode = (mode) => {
      const normalizedMode = ['closed', 'nav', 'brightness', 'status'].includes(mode) ? mode : 'closed';
      const activePanel = normalizedMode === 'brightness' || normalizedMode === 'status' ? normalizedMode : '';
      const state = host.compactDockState;

      state.moreToggle?.setAttribute('aria-expanded', normalizedMode === 'nav' ? 'true' : 'false');
      state.brightnessToggle?.setAttribute('aria-expanded', normalizedMode === 'brightness' ? 'true' : 'false');
      state.statusToggle?.setAttribute('aria-expanded', normalizedMode === 'status' ? 'true' : 'false');
      setHidden(state.surface, activePanel.length === 0);
      setHidden(state.backdrop, activePanel.length === 0);
      setElementText(state.panelTitle, resolvePanelTitle(normalizedMode));

      for (const panel of state.dockPanels)
      {
        const isActive = panel.getAttribute?.('data-shell-dock-panel') === activePanel;
        setHidden(panel, !isActive);
      }
    };
  }

  if (typeof host.applyProjection !== 'function')
  {
    host.applyProjection = (projection, notifications = []) => {
      const state = host.compactDockState;
      applyGlobalLightProjectionToTarget(state.globalLightTarget, projection);
      setElementText(state.statusValue, projection.status.dockValue);
      setElementText(state.statusSummary, projection.status.summary);
      setElementText(state.connectionState, projection.connection.label);
      setTone(state.connectionState, projection.connection.tone);
      setElementText(state.runtimeHealth, projection.runtime.label);
      setTone(state.runtimeHealth, projection.runtime.tone);
      setElementText(state.controlAuthority, projection.authority.label);
      setTone(state.controlAuthority, projection.authority.tone);
      state.statusToggle?.setAttribute('data-status-level', projection.status.level);
      state.statusToggle?.setAttribute('data-status-alert', projection.status.alert ? 'true' : 'false');
      state.statusToggle?.setAttribute('title', projection.status.dockTitle);
      state.notificationsHost?.setNotifications(notifications);
    };
  }

  if (typeof host.bindGlobalLightHandlers !== 'function')
  {
    host.bindGlobalLightHandlers = (handlers) => {
      bindGlobalLightTarget(host.compactDockState.globalLightTarget, handlers);
    };
  }

  if (typeof host.bindFrameHandlers !== 'function')
  {
    host.bindFrameHandlers = (handlers = {}) => {
      const state = host.compactDockState;
      if (state.frameHandlersBound === true)
      {
        return;
      }

      state.frameHandlersBound = true;
      state.brightnessToggle?.addEventListener?.('click', handlers.onBrightnessToggle);
      state.statusToggle?.addEventListener?.('click', handlers.onStatusToggle);
      state.moreToggle?.addEventListener?.('click', handlers.onMenuToggle);
      state.backdrop?.addEventListener?.('click', handlers.onBackdropDismiss);
      state.dismiss?.addEventListener?.('click', handlers.onDismiss);
    };
  }

  if (typeof host.bindDestinationHandler !== 'function')
  {
    host.bindDestinationHandler = (handler) => {
      const state = host.compactDockState;
      if (state.destinationHandlerBound === true)
      {
        return;
      }

      state.destinationHandlerBound = true;
      state.phoneNav?.addEventListener?.('click', handler);
      state.surface?.addEventListener?.('click', handler);
    };
  }

  if (typeof host.getDestinationLinks !== 'function')
  {
    host.getDestinationLinks = () => {
      return Array.from(host.compactDockState.surface?.querySelectorAll?.('[data-shell-destination-id]') ?? []);
    };
  }

  if (typeof host.setMoreCurrent !== 'function')
  {
    host.setMoreCurrent = (isCurrent) => {
      const moreToggle = host.compactDockState.moreToggle;
      moreToggle?.classList?.toggle?.('is-current', isCurrent);
      if (isCurrent)
      {
        moreToggle?.setAttribute?.('data-current', 'true');
      }
      else
      {
        moreToggle?.removeAttribute?.('data-current');
      }
    };
  }

  return host;
}

class PicoLedShellCompactDockElement extends ShellCompactDockElementBase
{
  connectedCallback()
  {
    connectShellCompactDockHost(this, this.ownerDocument ?? globalThis.document);
  }
}

if (typeof customElements !== 'undefined' && !customElements.get('picoled-shell-compact-dock'))
{
  customElements.define('picoled-shell-compact-dock', PicoLedShellCompactDockElement);
}