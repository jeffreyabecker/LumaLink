import { createApi } from './api/index.js';
import { StorageCache } from './storageCache.js';

const RuntimeStatusEndpoint = '/api/system/runtime';
const GlobalLightEndpoint = '/api/system/global-light';
const ShellGlobalLightCachePrefix = 'picoled:shell';
const ShellGlobalLightCacheEntryKey = 'global-light:v1';
const ShellGlobalLightCacheTtlMs = 30 * 1000;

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
  const cache = new StorageCache(storage, ShellGlobalLightCachePrefix, {
    ttlMs: ShellGlobalLightCacheTtlMs,
    validator: isValidGlobalLightSnapshot,
    getCurrentTime: () => now,
  });

  return cache.get(ShellGlobalLightCacheEntryKey);
}

export function writeCachedShellGlobalLight(snapshot, storage = globalThis.sessionStorage, now = Date.now())
{
  const cache = new StorageCache(storage, ShellGlobalLightCachePrefix, {
    ttlMs: ShellGlobalLightCacheTtlMs,
    validator: isValidGlobalLightSnapshot,
    getCurrentTime: () => now,
  });

  cache.set(ShellGlobalLightCacheEntryKey, snapshot);
}

async function getRuntimeStatus(api)
{
  return api.getSystemRuntimeStatus();
}

async function getGlobalLight(api)
{
  return api.getSystemGlobalLight();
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
      sources: [RuntimeStatusEndpoint],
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
      sources: [RuntimeStatusEndpoint, GlobalLightEndpoint],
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
      sources: [RuntimeStatusEndpoint],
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
      sources: [GlobalLightEndpoint],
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
  const api = await createApi({ fetchImpl });
  const [runtimeResult, globalLightResult] = await Promise.allSettled([
    getRuntimeStatus(api),
    getGlobalLight(api),
  ]);

  const globalLight = globalLightResult.status === 'fulfilled' ? globalLightResult.value : null;
  const storage = options?.storage ?? globalThis.sessionStorage;
  if (globalLight)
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
