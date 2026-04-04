export function createShellState()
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

export function normalizeFrameMode(mode)
{
  return ['closed', 'nav', 'brightness', 'status'].includes(mode) ? mode : 'closed';
}

export function createInitialState(app = {})
{
  return {
    ...createShellState(),
    frameMode: 'closed',
    navPendingPageId: '',
    breakpoint: 'desktop',
    shellArea: app.shellArea ?? 'unknown',
    phoneNavPlacement: app.phoneNavPlacement ?? 'none',
    statusDensity: 'full',
  };
}

export const renderActionKeys = Object.freeze([
  'bootstrap',
  'initializeChrome',
  'applyChromeState',
  'enqueueNotification',
  'setFrameMode',
  'setNavigationPending',
  'clearNavigationPending',
  'syncResponsiveState',
  'hydrateChrome',
  'refreshChrome',
  'hydrationFailed',
  'toggleGlobalPower',
  'commitBrightness',
]);