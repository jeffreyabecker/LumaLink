import type { ShellState } from '../state';

export interface GlobalLightControlHandlers
{
    onPowerToggle?: () => void;
    onBrightnessPreview?: (brightness: number, max: number) => void;
    onBrightnessCommit?: (brightness: number, max: number) => void;
}

export interface GlobalLightControlsHost extends HTMLElement
{
    applyState(state: ShellState): void;
    setHandlers(handlers: GlobalLightControlHandlers): void;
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

export function connectGlobalLightControlsHost(host: HTMLElement | null): GlobalLightControlsHost | null
{
    if (!(host instanceof HTMLElement))
    {
        return null;
    }

    const powerToggle = host.querySelector('[data-shell-power-toggle]');
    const powerLabel = host.querySelector('[data-shell-power-toggle-label]');
    const brightnessInput = host.querySelector('[data-shell-brightness-input]');
    const brightnessValues = Array.from(host.querySelectorAll('[data-shell-brightness-value]'));

    if (!(powerToggle instanceof HTMLButtonElement) || !(brightnessInput instanceof HTMLInputElement))
    {
        return null;
    }

    let handlers: GlobalLightControlHandlers = {};

    const updateBrightnessText = (brightness: number, max: number) => {
        const text = formatBrightnessPercent(brightness, max);
        for (const valueElement of brightnessValues)
        {
            if (valueElement instanceof HTMLElement)
            {
                valueElement.textContent = text;
            }
        }
    };

    powerToggle.addEventListener('click', () => {
        handlers.onPowerToggle?.();
    });

    brightnessInput.addEventListener('input', () => {
        const { brightness, max } = readBrightnessValue(brightnessInput);
        updateBrightnessText(brightness, max);
        handlers.onBrightnessPreview?.(brightness, max);
    });

    brightnessInput.addEventListener('change', () => {
        const { brightness, max } = readBrightnessValue(brightnessInput);
        handlers.onBrightnessCommit?.(brightness, max);
    });

    const controlsHost = host as GlobalLightControlsHost;
    controlsHost.applyState = (state) => {
        powerToggle.setAttribute('data-power', state.power);
        powerToggle.disabled = state.power !== 'on' && state.power !== 'off';
        powerToggle.title = state.power === 'on' ? 'Turn off global power' : 'Turn on global power';
        powerToggle.setAttribute('aria-label', powerToggle.title);

        if (powerLabel instanceof HTMLElement)
        {
            powerLabel.textContent = state.power === 'on' ? 'On' : state.power === 'off' ? 'Off' : 'Power';
        }

        brightnessInput.min = String(state.brightnessMin);
        brightnessInput.max = String(state.brightnessMax);
        brightnessInput.value = String(state.brightness);
        brightnessInput.disabled = !state.brightnessEnabled;
        updateBrightnessText(state.brightness, state.brightnessMax);
    };

    controlsHost.setHandlers = (nextHandlers) => {
        handlers = nextHandlers;
    };

    return controlsHost;
}

export class PicoLedGlobalLightControlsElement extends HTMLElement
{
    applyState(state: ShellState): void
    {
        connectGlobalLightControlsHost(this)?.applyState(state);
    }

    setHandlers(handlers: GlobalLightControlHandlers): void
    {
        connectGlobalLightControlsHost(this)?.setHandlers(handlers);
    }
}

if (typeof customElements !== 'undefined' && !customElements.get('picoled-global-light-controls'))
{
    customElements.define('picoled-global-light-controls', PicoLedGlobalLightControlsElement);
}