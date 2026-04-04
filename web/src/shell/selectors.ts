export function formatBrightnessPercent(brightness, max)
{
  if (typeof brightness !== 'number' || typeof max !== 'number' || max <= 0)
  {
    return '0%';
  }

  return `${Math.round((brightness / max) * 100)}%`;
}

function hasStatusAlert(state)
{
  if (state.statusLevel === 'warning' || state.statusLevel === 'critical')
  {
    return true;
  }

  return (state.notifications ?? []).some((notification) => notification?.level === 'warning' || notification?.level === 'error');
}

function createCompactStatusSummary(app, state)
{
  const brightnessText = formatBrightnessPercent(state.brightness, state.brightnessMax);
  let powerSummary = 'Light unavailable';

  if (state.power === 'on')
  {
    powerSummary = `On ${brightnessText}`;
  }
  else if (state.power === 'off')
  {
    powerSummary = `Off ${brightnessText}`;
  }

  return [state.connectionLabel, state.runtimeLabel, state.overrideSummary, powerSummary]
    .filter((value) => typeof value === 'string' && value.length > 0)
    .join(' · ');
}

function shouldShowConnectionPill(state)
{
  return state.statusLevel !== 'healthy' || state.connectionTone !== 'success';
}

function shouldShowRuntimePill(state)
{
  return state.statusLevel !== 'healthy' || state.runtimeTone !== 'success';
}

function shouldShowAuthorityPill(state)
{
  return state.statusLevel !== 'healthy' || state.overrideVisible;
}

function hasHealthyStatusSummary(app, state)
{
  return state.statusLevel === 'healthy'
    && app.shellRoot.getAttribute('data-shell-status-density') !== 'compact'
    && typeof state.statusSummary === 'string'
    && state.statusSummary.length > 0;
}

function shouldShowStatusGroup(app, state)
{
  return hasHealthyStatusSummary(app, state)
    || shouldShowConnectionPill(state)
    || shouldShowRuntimePill(state)
    || shouldShowAuthorityPill(state);
}

function resolveHealthyStatusSummary(state)
{
  if (state.power === 'on')
  {
    return `Ready · Power on · ${formatBrightnessPercent(state.brightness, state.brightnessMax)}`;
  }

  if (state.power === 'off')
  {
    return `Ready · Power off · ${formatBrightnessPercent(state.brightness, state.brightnessMax)}`;
  }

  return 'Ready';
}

function resolveFullStatusSummary(state)
{
  if (state.statusLevel === 'healthy')
  {
    return resolveHealthyStatusSummary(state);
  }

  return [state.connectionLabel, state.runtimeLabel, state.overrideSummary]
    .filter((value) => typeof value === 'string' && value.length > 0)
    .join(' · ');
}

export function resolveStatusLevel(state)
{
  if (state.connectionTone === 'danger' || state.runtimeTone === 'danger' || state.overrideTone === 'danger')
  {
    return 'critical';
  }

  if (state.overrideVisible || state.connectionTone === 'warning' || state.runtimeTone === 'warning')
  {
    return 'warning';
  }

  if (state.connectionTone === 'loading' || state.runtimeTone === 'loading')
  {
    return 'loading';
  }

  return 'healthy';
}

export function resolveRuntimeHealth(runtimeStatus)
{
  if (!runtimeStatus)
  {
    return { label: 'Waiting for runtime', tone: 'loading' };
  }

  if (runtimeStatus.degraded)
  {
    return { label: 'Runtime degraded', tone: 'warning' };
  }

  if (runtimeStatus.ready)
  {
    return { label: 'Runtime ready', tone: 'success' };
  }

  if (String(runtimeStatus.lifecycleState || '').toLowerCase().includes('fault'))
  {
    return { label: 'Runtime faulted', tone: 'danger' };
  }

  return { label: 'Runtime starting', tone: 'loading' };
}

export function resolveShellState(state)
{
  const resolvedState = { ...(state ?? {}) };
  resolvedState.statusLevel = resolveStatusLevel(resolvedState);
  resolvedState.statusSummary = resolveFullStatusSummary(resolvedState);
  return resolvedState;
}

export function createShellProjection(app, state)
{
  const brightnessText = formatBrightnessPercent(state.brightness, state.brightnessMax);
  const powerAvailable = state.power === 'on' || state.power === 'off';
  const powerIsOn = state.power === 'on';
  const powerLabel = powerIsOn ? 'On' : state.power === 'off' ? 'Off' : 'Power';
  const powerAction = powerIsOn ? 'Turn off global power' : 'Turn on global power';
  const powerTitle = powerAvailable ? powerAction : 'Global power unavailable';

  return {
    connection: {
      label: state.connectionLabel,
      tone: state.connectionTone,
      visible: shouldShowConnectionPill(state),
    },
    runtime: {
      label: state.runtimeLabel,
      tone: state.runtimeTone,
      visible: shouldShowRuntimePill(state),
    },
    authority: {
      label: state.overrideSummary,
      tone: state.overrideVisible ? state.overrideTone : 'success',
      visible: shouldShowAuthorityPill(state),
    },
    status: {
      level: state.statusLevel,
      summary: state.statusSummary,
      compactSummary: createCompactStatusSummary(app, state),
      compactVisible: false,
      groupVisible: shouldShowStatusGroup(app, state),
      hasSummary: hasHealthyStatusSummary(app, state),
      alert: hasStatusAlert(state),
      dockValue: state.statusLevel === 'healthy' ? 'Ready' : 'Alert',
      dockTitle: `Status: ${state.statusSummary}`,
    },
    power: {
      state: state.power,
      label: powerLabel,
      disabled: !powerAvailable,
      ariaLabel: powerTitle,
      title: powerTitle,
    },
    brightness: {
      min: String(state.brightnessMin),
      max: String(state.brightnessMax),
      value: String(state.brightness),
      disabled: state.brightnessEnabled === false,
      text: brightnessText,
      dockTitle: `Brightness ${brightnessText}`,
    },
  };
}