const ShellGlobalLightControlsElementBase = globalThis.HTMLElement ?? class {};

function setElementText(element, value)
{
  if (!element)
  {
    return;
  }

  element.textContent = value;
}

function formatBrightnessPreview(value, max)
{
  if (typeof value !== 'number' || typeof max !== 'number' || max <= 0)
  {
    return '0%';
  }

  return `${Math.round((value / max) * 100)}%`;
}

export function createGlobalLightControlTarget(host, selectors)
{
  if (!host)
  {
    return null;
  }

  return {
    powerToggle: host.querySelector?.(selectors.powerToggleSelector) ?? null,
    powerLabel: selectors.powerLabelSelector ? host.querySelector?.(selectors.powerLabelSelector) ?? null : null,
    brightnessInput: host.querySelector?.(selectors.brightnessInputSelector) ?? null,
    brightnessValueElements: (selectors.brightnessValueSelectors ?? [])
      .map((selector) => host.querySelector?.(selector) ?? null)
      .filter(Boolean),
    brightnessTitleElements: (selectors.brightnessTitleSelectors ?? [])
      .map((selector) => host.querySelector?.(selector) ?? null)
      .filter(Boolean),
  };
}

export function applyGlobalLightProjectionToTarget(target, projection)
{
  if (!target || !projection)
  {
    return;
  }

  if (target.powerToggle)
  {
    target.powerToggle.setAttribute('data-power', projection.power.state);
    target.powerToggle.disabled = projection.power.disabled;
    target.powerToggle.setAttribute('aria-label', projection.power.ariaLabel);
    target.powerToggle.setAttribute('title', projection.power.title);
  }

  setElementText(target.powerLabel, projection.power.label);

  if (target.brightnessInput)
  {
    target.brightnessInput.min = projection.brightness.min;
    target.brightnessInput.max = projection.brightness.max;
    target.brightnessInput.value = projection.brightness.value;
    target.brightnessInput.disabled = projection.brightness.disabled;
  }

  for (const element of target.brightnessValueElements ?? [])
  {
    setElementText(element, projection.brightness.text);
  }

  for (const element of target.brightnessTitleElements ?? [])
  {
    element.setAttribute?.('title', projection.brightness.dockTitle);
  }
}

export function bindGlobalLightTarget(target, handlers = {})
{
  if (!target || target.isBound === true)
  {
    return;
  }

  target.isBound = true;

  target.powerToggle?.addEventListener?.('click', async () => {
    await handlers.onPowerToggle?.();
  });

  target.brightnessInput?.addEventListener?.('input', (event) => {
    const value = Number(event?.target?.value ?? 0);
    const max = Number(target.brightnessInput?.max ?? 255);
    const brightnessText = formatBrightnessPreview(value, max);

    for (const element of target.brightnessValueElements ?? [])
    {
      setElementText(element, brightnessText);
    }

    handlers.onBrightnessPreview?.(value, max);
  });

  target.brightnessInput?.addEventListener?.('change', async (event) => {
    const brightness = Number(event?.target?.value ?? 0);
    const max = Number(target.brightnessInput?.max ?? 255);
    await handlers.onBrightnessCommit?.(brightness, max);
  });
}

export function connectShellGlobalLightControlsHost(host)
{
  if (!host)
  {
    return null;
  }

  if (!host.globalLightTarget)
  {
    host.globalLightTarget = createGlobalLightControlTarget(host, {
      powerToggleSelector: '[data-shell-power-toggle]',
      powerLabelSelector: '[data-shell-power-toggle-label]',
      brightnessInputSelector: '[data-shell-brightness-input]',
      brightnessValueSelectors: ['[data-shell-brightness-value]'],
      brightnessTitleSelectors: [],
    });
  }

  if (typeof host.applyProjection !== 'function')
  {
    host.applyProjection = (projection) => {
      applyGlobalLightProjectionToTarget(host.globalLightTarget, projection);
    };
  }

  if (typeof host.bindHandlers !== 'function')
  {
    host.bindHandlers = (handlers) => {
      bindGlobalLightTarget(host.globalLightTarget, handlers);
    };
  }

  return host;
}

class PicoLedGlobalLightControlsElement extends ShellGlobalLightControlsElementBase
{
  connectedCallback()
  {
    connectShellGlobalLightControlsHost(this);
  }
}

if (typeof customElements !== 'undefined' && !customElements.get('picoled-global-light-controls'))
{
  customElements.define('picoled-global-light-controls', PicoLedGlobalLightControlsElement);
}