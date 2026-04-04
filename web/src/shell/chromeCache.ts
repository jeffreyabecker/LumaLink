import type { GlobalLightSnapshot } from '../api/generated-client';

import { StorageCache } from '../storageCache';

const GlobalLightCachePrefix = 'picoled:shell';
const GlobalLightCacheEntryKey = 'global-light:v1';
const GlobalLightCacheTtlMs = 30 * 1000;

export class ShellChromeCache
{
  constructor(storage, options = {})
  {
    const now = options.getCurrentTime ?? (() => Date.now());
    this.globalLightCache = new StorageCache<GlobalLightSnapshot>(storage, GlobalLightCachePrefix, {
      ttlMs: options.ttlMs ?? GlobalLightCacheTtlMs,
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