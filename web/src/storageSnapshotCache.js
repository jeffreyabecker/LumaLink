function hasStorageApi(storage)
{
  return Boolean(storage)
    && typeof storage.getItem === 'function'
    && typeof storage.setItem === 'function';
}

export function resolveSnapshotCacheStorage(storage)
{
  return hasStorageApi(storage) ? storage : null;
}

export function readExpiringSnapshotCache(cacheKey, validateSnapshot, storage, now = Date.now())
{
  const activeStorage = resolveSnapshotCacheStorage(storage);
  if (!activeStorage || typeof cacheKey !== 'string' || cacheKey.length === 0)
  {
    return null;
  }

  try
  {
    const rawValue = activeStorage.getItem(cacheKey);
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
      activeStorage.removeItem?.(cacheKey);
      return null;
    }

    return typeof validateSnapshot === 'function' && validateSnapshot(parsed.snapshot)
      ? parsed.snapshot
      : null;
  }
  catch
  {
    return null;
  }
}

export function writeExpiringSnapshotCache(cacheKey, ttlMs, snapshot, validateSnapshot, storage, now = Date.now())
{
  const activeStorage = resolveSnapshotCacheStorage(storage);
  if (!activeStorage
    || typeof cacheKey !== 'string'
    || cacheKey.length === 0
    || !Number.isInteger(ttlMs)
    || ttlMs <= 0
    || typeof validateSnapshot !== 'function'
    || !validateSnapshot(snapshot))
  {
    return;
  }

  const payload = {
    expiresAt: now + ttlMs,
    snapshot,
  };

  try
  {
    activeStorage.setItem(cacheKey, JSON.stringify(payload));
  }
  catch
  {
    // Ignore storage failures and fall back to uncached reads.
  }
}