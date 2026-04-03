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

function hasStatusAlert(state)
{
  if (state.statusLevel === 'warning' || state.statusLevel === 'critical')
  {
    return true;
  }

  return (state.notifications ?? []).some((notification) => notification?.level === 'warning' || notification?.level === 'error');
}

export function formatBrightnessPercent(brightness, max)
{
  if (typeof brightness !== 'number' || typeof max !== 'number' || max <= 0)
  {
    return '0%';
  }

  return `${Math.round((brightness / max) * 100)}%`;
}

function createCompactStatusSummary(context, state)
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

function hasHealthyStatusSummary(context, state)
{
  return state.statusLevel === 'healthy'
    && context.shellRoot.getAttribute('data-shell-status-density') !== 'compact'
    && typeof state.statusSummary === 'string'
    && state.statusSummary.length > 0;
}

function shouldShowStatusGroup(context, state)
{
  return hasHealthyStatusSummary(context, state)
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

function resolveStatusLevel(state)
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

function createShellChromeProjection(context, state)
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
      compactSummary: createCompactStatusSummary(context, state),
      compactVisible: false,
      groupVisible: shouldShowStatusGroup(context, state),
      hasSummary: hasHealthyStatusSummary(context, state),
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

export function createShellChromeState()
{
  return {
    connectionLabel: 'Connecting',
    connectionTone: 'loading',
    runtimeLabel: 'Waiting for runtime',
    runtimeTone: 'loading',
    power: 'unknown',
    brightness: 0,
    brightnessMin: 0,
    brightnessMax: 255,
    brightnessEnabled: false,
    statusLevel: 'loading',
    statusSummary: 'Connecting',
    overrideVisible: false,
    overrideTone: 'success',
    overrideSummary: 'Local control active',
    freshnessLevel: 'fresh',
    freshnessSummary: 'Shell state live',
    refreshStrategy: 'polling',
    refreshIntervalMs: 15000,
    staleAfterMs: 30000,
    notifications: [],
  };
}

export function renderShellChromeState(context, state)
{
  const resolvedState = {
    ...createShellChromeState(),
    ...(state ?? {}),
  };

  resolvedState.statusLevel = resolveStatusLevel(resolvedState);
  resolvedState.statusSummary = resolveFullStatusSummary(resolvedState);
  context.shellState = resolvedState;

  const projection = createShellChromeProjection(context, resolvedState);
  setElementText(context.connectionState, projection.connection.label);
  setTone(context.connectionState, projection.connection.tone);
  setHidden(context.connectionState, !projection.connection.visible);
  setElementText(context.dockConnectionState, projection.connection.label);
  setTone(context.dockConnectionState, projection.connection.tone);
  setElementText(context.runtimeHealth, projection.runtime.label);
  setTone(context.runtimeHealth, projection.runtime.tone);
  setHidden(context.runtimeHealth, !projection.runtime.visible);
  setElementText(context.dockRuntimeHealth, projection.runtime.label);
  setTone(context.dockRuntimeHealth, projection.runtime.tone);
  setElementText(context.controlAuthority, projection.authority.label);
  setTone(context.controlAuthority, projection.authority.tone);
  setHidden(context.controlAuthority, !projection.authority.visible);
  setElementText(context.dockControlAuthority, projection.authority.label);
  setTone(context.dockControlAuthority, projection.authority.tone);
  setElementText(context.compactSummary, projection.status.compactSummary);
  setElementText(context.dockStatusSummary, projection.status.summary);
  setElementText(context.dockStatusValue, projection.status.dockValue);
  setHidden(context.compactSummary, !projection.status.compactVisible);
  setHidden(context.statusGroup, !projection.status.groupVisible);
  context.shellRoot.setAttribute('data-shell-status-level', projection.status.level);
  context.shellRoot.setAttribute('data-shell-freshness-level', resolvedState.freshnessLevel);
  context.shellRoot.setAttribute('data-shell-status-summary', projection.status.summary);
  context.shellRoot.setAttribute('data-shell-has-status-summary', projection.status.hasSummary ? 'true' : 'false');
  context.globalLightControls?.applyProjection(projection);
  context.notificationsHost?.setNotifications(resolvedState.notifications ?? []);
  context.compactDock?.applyProjection(projection, resolvedState.notifications ?? []);
  return resolvedState;
}

export function applyShellChromeState(context, nextState)
{
  return context.shellStore.dispatch('applyChromeState', nextState ?? {});
}

export function enqueueShellNotification(context, notification)
{
  return context.shellStore.dispatch('enqueueNotification', notification);
}