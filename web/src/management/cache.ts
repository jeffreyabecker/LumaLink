import { StorageCache } from '../storageCache';

export interface SnapshotCacheOptions<TSnapshot>
{
  storage?: Storage | null | undefined;
  keyPrefix: string;
  entryKey: string;
  ttlMs?: number;
  getCurrentTime?: () => number;
}

function resolveNow(getCurrentTime)
{
  return typeof getCurrentTime === 'function' ? getCurrentTime() : Date.now();
}

export function createSnapshotCache<TSnapshot>(options: SnapshotCacheOptions<TSnapshot>)
{
  const {
    storage = globalThis.localStorage,
    keyPrefix,
    entryKey,
    ttlMs = 5 * 60 * 1000,
    getCurrentTime = () => Date.now(),
  } = options;

  if (typeof keyPrefix !== 'string' || keyPrefix.trim().length === 0)
  {
    throw new TypeError('Snapshot cache requires a non-empty keyPrefix.');
  }

  if (typeof entryKey !== 'string' || entryKey.trim().length === 0)
  {
    throw new TypeError('Snapshot cache requires a non-empty entryKey.');
  }

  function createCache(storageOverride = storage, now = resolveNow(getCurrentTime))
  {
    return new StorageCache<TSnapshot>(storageOverride, keyPrefix, {
      ttlMs,
      getCurrentTime: () => now,
    });
  }

  return {
    entryKey,
    keyPrefix,
    ttlMs,
    read(storageOverride = storage, now = resolveNow(getCurrentTime))
    {
      return createCache(storageOverride, now).get(entryKey);
    },
    write(snapshot, storageOverride = storage, now = resolveNow(getCurrentTime))
    {
      return createCache(storageOverride, now).set(entryKey, snapshot);
    },
    delete(storageOverride = storage)
    {
      return createCache(storageOverride).delete(entryKey);
    },
    clear(storageOverride = storage)
    {
      return createCache(storageOverride).clear();
    },
  };
}