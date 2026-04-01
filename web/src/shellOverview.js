const RuntimeStatusEndpoint = '/api/system/runtime/status';
const GlobalLightEndpoint = '/api/system/global-light';
const ShellGlobalLightCacheKey = 'picoled:shell:global-light:v1';
const ShellGlobalLightCacheTtlMs = 30 * 1000;

function getStorage(storage = globalThis.sessionStorage)
{
  if (!storage || typeof storage.getItem !== 'function' || typeof storage.setItem !== 'function')
  {
    return null;
  }

  return storage;
}

function isValidGlobalLightSnapshot(snapshot)
{
  return Boolean(snapshot)
    && typeof snapshot === 'object'
    && typeof snapshot.power === 'string'
    && Number.isFinite(snapshot.brightness)
    && typeof snapshot.brightnessRange === 'object'
    && Number.isFinite(snapshot.brightnessRange?.min)
    && Number.isFinite(snapshot.brightnessRange?.max)
    && (!('schemaVersion' in snapshot) || Number.isInteger(snapshot.schemaVersion))
    && (!('stateVersion' in snapshot) || Number.isInteger(snapshot.stateVersion));
}

  export function readCachedShellGlobalLight(storage = globalThis.sessionStorage, now = Date.now())
{
  const activeStorage = getStorage(storage);
  if (!activeStorage)
  {
    return null;
  }

  try
  {
    const rawValue = activeStorage.getItem(ShellGlobalLightCacheKey);
    if (!rawValue)
    {
      return null;
    }

    const parsed = JSON.parse(rawValue);
    if (!parsed || typeof parsed !== 'object')
    {
      return null;
    }

    if (!Number.isInteger(parsed.expiresAt) || parsed.expiresAt <= now)
    {
      activeStorage.removeItem?.(ShellGlobalLightCacheKey);
      return null;
    }

    return isValidGlobalLightSnapshot(parsed.snapshot) ? parsed.snapshot : null;
  }
  catch
  {
    return null;
  }
}

export function writeCachedShellGlobalLight(snapshot, storage = globalThis.sessionStorage, now = Date.now())
{
  const activeStorage = getStorage(storage);
  if (!activeStorage || !isValidGlobalLightSnapshot(snapshot))
  {
    return;
  }

  const payload = {
    expiresAt: now + ShellGlobalLightCacheTtlMs,
    snapshot,
  };

  try
  {
    activeStorage.setItem(ShellGlobalLightCacheKey, JSON.stringify(payload));
  }
  catch
  {
    // Ignore storage failures and fall back to uncached reads.
  }
}

async function requestJson(endpoint, init, fetchImpl = fetch)
{
  const response = await fetchImpl(endpoint, {
    headers: {
      Accept: 'application/json',
      ...(init?.body ? { 'Content-Type': 'application/json' } : {}),
    },
    ...init,
  });

  if (!response.ok)
  {
    throw new Error(`${init?.method ?? 'GET'} ${endpoint} -> HTTP ${response.status}`);
  }

  return response.status === 204 ? null : response.json();
}

export function deriveShellDiagnostics({ runtimeStatus = null, runtimeError = null, globalLight = null, globalLightError = null } = {})
{
  const degradedReasons = Array.isArray(runtimeStatus?.degradedReasons)
    ? runtimeStatus.degradedReasons.filter((reason) => typeof reason === 'string' && reason.length > 0)
    : [];

  if (runtimeStatus?.degraded)
  {
    return {
      active: true,
      tone: 'warning',
      summary: 'Runtime degraded',
      detail: degradedReasons.join(' ') || 'One or more runtime surfaces need attention.',
      sources: ['system.runtime.status.get'],
      reasons: degradedReasons,
      affectedScopes: ['global'],
      localWritesAllowed: true,
    };
  }

  if (runtimeError && globalLightError)
  {
    return {
      active: true,
      tone: 'danger',
      summary: 'Shell control unavailable',
      detail: 'Runtime status and global light surfaces are both unavailable.',
      sources: ['system.runtime.status.get', 'system.global-light.get'],
      reasons: ['Runtime status unavailable', 'Global light unavailable'],
      affectedScopes: ['global'],
      localWritesAllowed: false,
    };
  }

  if (runtimeError)
  {
    return {
      active: true,
      tone: 'warning',
      summary: 'Runtime status unavailable',
      detail: 'The shell could not refresh runtime status. Control state may be stale.',
      sources: ['system.runtime.status.get'],
      reasons: ['Runtime status unavailable'],
      affectedScopes: ['global'],
      localWritesAllowed: !!globalLight,
    };
  }

  if (globalLightError)
  {
    return {
      active: true,
      tone: 'warning',
      summary: 'Global controls unavailable',
      detail: 'The shell could not refresh global power and brightness state.',
      sources: ['system.global-light.get'],
      reasons: ['Global light unavailable'],
      affectedScopes: ['global'],
      localWritesAllowed: false,
    };
  }

  return {
    active: false,
    tone: 'warning',
    summary: 'Local control active',
    detail: '',
    sources: [],
    reasons: [],
    affectedScopes: [],
    localWritesAllowed: true,
  };
}

export function createShellOverview({ runtimeStatus = null, runtimeError = null, globalLight = null, globalLightError = null } = {})
{
  const diagnostics = deriveShellDiagnostics({ runtimeStatus, runtimeError, globalLight, globalLightError });
  const partial = !!(runtimeError || globalLightError);
  const notifications = [];
  const freshness = {
    strategy: 'polling',
    pollIntervalMs: 15000,
    staleAfterMs: 30000,
    level: partial ? 'stale' : 'fresh',
    summary: partial ? 'Shell state may be stale' : 'Shell state live',
  };

  if (partial)
  {
    notifications.push({
      level: 'warning',
      message: 'Shell hydration loaded partial data; some shell state may be stale.',
    });
  }

  return {
    runtimeStatus,
    globalLight,
    diagnostics,
    freshness,
    notifications,
    partial,
  };
}

export async function readShellOverview(fetchImpl = fetch, options = {})
{
  const storage = options?.storage ?? globalThis.sessionStorage;
  const cachedGlobalLight = readCachedShellGlobalLight(storage);
  const globalLightRequest = cachedGlobalLight
    ? Promise.resolve(cachedGlobalLight)
    : requestJson(GlobalLightEndpoint, undefined, fetchImpl);

  const [runtimeResult, globalLightResult] = await Promise.allSettled([
    requestJson(RuntimeStatusEndpoint, undefined, fetchImpl),
    globalLightRequest,
  ]);

  const globalLight = globalLightResult.status === 'fulfilled' ? globalLightResult.value : null;
  if (!cachedGlobalLight && globalLight)
  {
    writeCachedShellGlobalLight(globalLight, storage);
  }

  return createShellOverview({
    runtimeStatus: runtimeResult.status === 'fulfilled' ? runtimeResult.value : null,
    runtimeError: runtimeResult.status === 'rejected' ? runtimeResult.reason : null,
    globalLight,
    globalLightError: globalLightResult.status === 'rejected' ? globalLightResult.reason : null,
  });
}

export async function readShellDiagnostics(fetchImpl = fetch)
{
  const overview = await readShellOverview(fetchImpl);
  return overview.diagnostics;
}
