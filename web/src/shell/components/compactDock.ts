import type { ShellFrameMode, ShellNotification, ShellState } from '../state';
import { connectNotificationsHost, type ShellNotificationsHost } from './notifications';

export interface CompactDockHandlers
{
    onPowerToggle?: () => void;
    onBrightnessPreview?: (brightness: number, max: number) => void;
    onBrightnessCommit?: (brightness: number, max: number) => void;
    onFrameModeChange?: (mode: ShellFrameMode) => void;
    onClose?: () => void;
}

export interface CompactDockHost extends HTMLElement
{
    applyState(state: ShellState, notifications?: ShellNotification[]): void;
    setFrameMode(mode: ShellFrameMode): void;
    setMoreCurrent(current: boolean): void;
    setHandlers(handlers: CompactDockHandlers): void;
    getDestinationLinks(): HTMLAnchorElement[];
}

function formatBrightnessPercent(brightness: number, max: number): string
{
    if (!Number.isFinite(brightness) || !Number.isFinite(max) || max <= 0)
    {
        return '0%';
    }

    return `${Math.round((brightness / max) * 100)}%`;
}

function readBrightnessValue(input: HTMLInputElement): { brightness: number; max: number }
{
    const brightness = Number.parseInt(input.value, 10);
    const max = Number.parseInt(input.max || '255', 10);

    return {
        brightness: Number.isFinite(brightness) ? brightness : 0,
        max: Number.isFinite(max) && max > 0 ? max : 255,
    };
}

export function connectDockHost(host: HTMLElement | null): CompactDockHost | null
{
    if (!(host instanceof HTMLElement))
    {
        return null;
    }

    const powerToggle = host.querySelector('[data-shell-dock-power-toggle]');
    const powerLabel = host.querySelector('[data-shell-dock-power-label]');
    const brightnessToggle = host.querySelector('[data-shell-dock-brightness-toggle]');
    const brightnessValue = host.querySelector('[data-shell-dock-brightness-value]');
    const brightnessInput = host.querySelector('[data-shell-dock-brightness-input]');
    const brightnessPanelValue = host.querySelector('[data-shell-dock-brightness-panel-value]');
    const statusToggle = host.querySelector('[data-shell-dock-status-toggle]');
    const statusValue = host.querySelector('[data-shell-dock-status-value]');
    const statusSummary = host.querySelector('[data-shell-dock-status-summary]');
    const connectionState = host.querySelector('[data-shell-dock-connection-state]');
    const runtimeHealth = host.querySelector('[data-shell-dock-runtime-health]');
    const controlAuthority = host.querySelector('[data-shell-dock-control-authority]');
    const moreToggle = host.querySelector('[data-shell-more-toggle]');
    const moreBackdrop = host.querySelector('[data-shell-more-backdrop]');
    const moreDismiss = host.querySelector('[data-shell-more-dismiss]');
    const phoneMoreSurface = host.querySelector('[data-shell-phone-more-surface]');
    const panelTitle = host.querySelector('[data-shell-dock-panel-title]');
    const brightnessPanel = host.querySelector('[data-shell-dock-panel="brightness"]');
    const statusPanel = host.querySelector('[data-shell-dock-panel="status"]');
    const menuPanel = host.querySelector('[data-shell-dock-panel="menu"]');
    const notificationsHost = connectNotificationsHost(host.querySelector('[data-shell-notifications="compact"]'));

    if (!(powerToggle instanceof HTMLButtonElement)
        || !(brightnessToggle instanceof HTMLButtonElement)
        || !(statusToggle instanceof HTMLButtonElement)
        || !(moreToggle instanceof HTMLButtonElement)
        || !(brightnessInput instanceof HTMLInputElement)
        || !(phoneMoreSurface instanceof HTMLElement)
        || !(moreBackdrop instanceof HTMLButtonElement))
    {
        return null;
    }

    let handlers: CompactDockHandlers = {};

    const setFrameMode = (mode: ShellFrameMode) => {
        const isBrightness = mode === 'brightness';
        const isStatus = mode === 'status';

        brightnessToggle.setAttribute('aria-expanded', isBrightness ? 'true' : 'false');
        statusToggle.setAttribute('aria-expanded', isStatus ? 'true' : 'false');
        moreToggle.setAttribute('aria-expanded', mode === 'nav' ? 'true' : 'false');
        phoneMoreSurface.hidden = !(isBrightness || isStatus);
        moreBackdrop.hidden = !(isBrightness || isStatus);

        if (brightnessPanel instanceof HTMLElement)
        {
            brightnessPanel.hidden = !isBrightness;
        }

        if (statusPanel instanceof HTMLElement)
        {
            statusPanel.hidden = !isStatus;
        }

        if (menuPanel instanceof HTMLElement)
        {
            menuPanel.hidden = true;
        }

        if (panelTitle instanceof HTMLElement)
        {
            panelTitle.textContent = isBrightness ? 'Brightness' : isStatus ? 'Status' : 'Menu';
        }
    };

    const toggleFrameMode = (mode: ShellFrameMode) => {
        const nextMode = host.getAttribute('data-frame-mode') === mode ? 'closed' : mode;
        handlers.onFrameModeChange?.(nextMode as ShellFrameMode);
    };

    powerToggle.addEventListener('click', () => {
        handlers.onPowerToggle?.();
    });

    brightnessToggle.addEventListener('click', () => {
        toggleFrameMode('brightness');
    });

    statusToggle.addEventListener('click', () => {
        toggleFrameMode('status');
    });

    moreToggle.addEventListener('click', () => {
        toggleFrameMode('nav');
    });

    moreBackdrop.addEventListener('click', () => {
        handlers.onClose?.();
    });

    if (moreDismiss instanceof HTMLButtonElement)
    {
        moreDismiss.addEventListener('click', () => {
            handlers.onClose?.();
        });
    }

    brightnessInput.addEventListener('input', () => {
        const { brightness, max } = readBrightnessValue(brightnessInput);
        const text = formatBrightnessPercent(brightness, max);
        if (brightnessValue instanceof HTMLElement)
        {
            brightnessValue.textContent = text;
        }
        if (brightnessPanelValue instanceof HTMLElement)
        {
            brightnessPanelValue.textContent = text;
        }
        handlers.onBrightnessPreview?.(brightness, max);
    });

    brightnessInput.addEventListener('change', () => {
        const { brightness, max } = readBrightnessValue(brightnessInput);
        handlers.onBrightnessCommit?.(brightness, max);
    });

    const dockHost = host as CompactDockHost;
    dockHost.applyState = (state, notifications = []) => {
        const brightnessText = formatBrightnessPercent(state.brightness, state.brightnessMax);
        const statusLevel = state.statusLevel;
        const powerText = state.power === 'on' ? 'On' : state.power === 'off' ? 'Off' : 'Power';

        powerToggle.setAttribute('data-power', state.power);
        powerToggle.disabled = state.power !== 'on' && state.power !== 'off';
        if (powerLabel instanceof HTMLElement)
        {
            powerLabel.textContent = powerText;
        }

        brightnessInput.min = String(state.brightnessMin);
        brightnessInput.max = String(state.brightnessMax);
        brightnessInput.value = String(state.brightness);
        brightnessInput.disabled = !state.brightnessEnabled;

        if (brightnessValue instanceof HTMLElement)
        {
            brightnessValue.textContent = brightnessText;
        }

        if (brightnessPanelValue instanceof HTMLElement)
        {
            brightnessPanelValue.textContent = brightnessText;
        }

        if (statusValue instanceof HTMLElement)
        {
            statusValue.textContent = statusLevel === 'healthy' ? 'Ready' : 'Alert';
        }

        if (statusToggle instanceof HTMLButtonElement)
        {
            statusToggle.setAttribute('data-status-level', statusLevel);
            statusToggle.setAttribute('data-status-alert', statusLevel === 'warning' || statusLevel === 'critical' ? 'true' : 'false');
        }

        if (statusSummary instanceof HTMLElement)
        {
            statusSummary.textContent = state.statusSummary;
        }

        if (connectionState instanceof HTMLElement)
        {
            connectionState.textContent = state.connectionLabel;
            connectionState.setAttribute('data-tone', state.connectionTone);
            connectionState.hidden = statusLevel === 'healthy' && state.connectionTone === 'success';
        }

        if (runtimeHealth instanceof HTMLElement)
        {
            runtimeHealth.textContent = state.runtimeLabel;
            runtimeHealth.setAttribute('data-tone', state.runtimeTone);
            runtimeHealth.hidden = statusLevel === 'healthy' && state.runtimeTone === 'success';
        }

        if (controlAuthority instanceof HTMLElement)
        {
            controlAuthority.textContent = state.overrideSummary;
            controlAuthority.setAttribute('data-tone', state.overrideVisible ? state.overrideTone : 'success');
            controlAuthority.hidden = statusLevel === 'healthy' && !state.overrideVisible;
        }

        notificationsHost?.setNotifications(notifications);
    };

    dockHost.setFrameMode = (mode) => {
        host.setAttribute('data-frame-mode', mode);
        setFrameMode(mode);
    };

    dockHost.setMoreCurrent = (current) => {
        moreToggle.classList.toggle('is-current', current);
        moreToggle.setAttribute('data-current', current ? 'true' : 'false');
    };

    dockHost.setHandlers = (nextHandlers) => {
        handlers = nextHandlers;
    };

    dockHost.getDestinationLinks = () => {
        return Array.from(host.querySelectorAll('.picoled-shell__destination-link'));
    };

    setFrameMode('closed');
    return dockHost;
}

export class PicoLedShellCompactDockElement extends HTMLElement
{
    applyState(state: ShellState, notifications: ShellNotification[] = []): void
    {
        connectDockHost(this)?.applyState(state, notifications);
    }

    setFrameMode(mode: ShellFrameMode): void
    {
        connectDockHost(this)?.setFrameMode(mode);
    }

    setMoreCurrent(current: boolean): void
    {
        connectDockHost(this)?.setMoreCurrent(current);
    }

    setHandlers(handlers: CompactDockHandlers): void
    {
        connectDockHost(this)?.setHandlers(handlers);
    }

    getDestinationLinks(): HTMLAnchorElement[]
    {
        return connectDockHost(this)?.getDestinationLinks() ?? [];
    }
}

if (typeof customElements !== 'undefined' && !customElements.get('picoled-shell-compact-dock'))
{
    customElements.define('picoled-shell-compact-dock', PicoLedShellCompactDockElement);
}