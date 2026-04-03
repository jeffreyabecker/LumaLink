import { StorageCache } from '../storageCache.js';

const GlobalLightCachePrefix = 'picoled:shell';
const GlobalLightCacheEntryKey = 'global-light:v1';
const GlobalLightCacheTtlMs = 30 * 1000;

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

export class ShellChromeCache
{
  constructor(storage, options = {})
  {
    const now = options.getCurrentTime ?? (() => Date.now());
    this.globalLightCache = new StorageCache(storage, GlobalLightCachePrefix, {
      ttlMs: options.ttlMs ?? GlobalLightCacheTtlMs,
      validator: isValidGlobalLightSnapshot,
      getCurrentTime: now,
    });
  }

  readGlobalLight()
  {
    return this.globalLightCache.get(GlobalLightCacheEntryKey);
  }

  writeGlobalLight(snapshot)
  {
    return this.globalLightCache.set(GlobalLightCacheEntryKey, snapshot);
  }
}

export function readCachedGlobalLight(storage = globalThis.sessionStorage, now = Date.now())
{
  return new ShellChromeCache(storage, {
    getCurrentTime: () => now,
  }).readGlobalLight();
}

export function writeCachedGlobalLight(snapshot, storage = globalThis.sessionStorage, now = Date.now())
{
  return new ShellChromeCache(storage, {
    getCurrentTime: () => now,
  }).writeGlobalLight(snapshot);
}