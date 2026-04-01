const OutputCapabilitiesCacheKey = 'picoled:settings:outputs:capabilities:v1';
const OutputCapabilitiesCacheTtlMs = 12 * 60 * 60 * 1000;

function getStorage(storage = globalThis.localStorage)
{
  if (!storage || typeof storage.getItem !== 'function' || typeof storage.setItem !== 'function')
  {
    return null;
  }

  return storage;
}

function isValidSnapshot(snapshot)
{
  return Boolean(snapshot)
    && typeof snapshot === 'object'
    && Array.isArray(snapshot.capabilities)
    && Number.isInteger(snapshot.schemaVersion)
    && Number.isInteger(snapshot.capabilityVersion);
}

export function readCachedOutputCapabilities(storage = globalThis.localStorage, now = Date.now())
{
  const activeStorage = getStorage(storage);
  if (!activeStorage)
  {
    return null;
  }

  try
  {
    const rawValue = activeStorage.getItem(OutputCapabilitiesCacheKey);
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
      activeStorage.removeItem?.(OutputCapabilitiesCacheKey);
      return null;
    }

    return isValidSnapshot(parsed.snapshot) ? parsed.snapshot : null;
  }
  catch
  {
    return null;
  }
}

export function writeCachedOutputCapabilities(snapshot, storage = globalThis.localStorage, now = Date.now())
{
  const activeStorage = getStorage(storage);
  if (!activeStorage || !isValidSnapshot(snapshot))
  {
    return;
  }

  const payload = {
    expiresAt: now + OutputCapabilitiesCacheTtlMs,
    snapshot,
  };

  try
  {
    activeStorage.setItem(OutputCapabilitiesCacheKey, JSON.stringify(payload));
  }
  catch
  {
    // Ignore storage failures and fall back to uncached reads.
  }
}
