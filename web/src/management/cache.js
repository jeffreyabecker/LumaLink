import { StorageCache } from '../storageCache.js';

function resolveNow(getCurrentTime)
{
  return typeof getCurrentTime === 'function' ? getCurrentTime() : Date.now();
}

export function createSnapshotCache(options = {})
{
  const {
    storage = globalThis.localStorage,
    keyPrefix,
    entryKey,
    ttlMs = 5 * 60 * 1000,
    validator = () => true,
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
    return new StorageCache(storageOverride, keyPrefix, {
      ttlMs,
      validator,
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