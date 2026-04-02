const PaletteManagementCacheKey = 'picoled:settings:palettes:snapshot:v1';
const PaletteManagementCacheTtlMs = 24 * 60 * 60 * 1000;

function getStorage(storage = globalThis.localStorage)
{
  if (!storage || typeof storage.getItem !== 'function' || typeof storage.setItem !== 'function')
  {
    return null;
  }

  return storage;
}

function isValidPaletteRecord(record)
{
  return Boolean(record)
    && typeof record === 'object'
    && typeof record.id === 'string'
    && record.id.length > 0
    && typeof record.displayName === 'string'
    && record.displayName.length > 0
    && typeof record.stops === 'string'
    && record.stops.length > 0;
}

function isValidCuration(curation)
{
  return Boolean(curation)
    && typeof curation === 'object'
    && Number.isInteger(curation.schemaVersion)
    && Array.isArray(curation.curatedSavedPaletteIds)
    && Array.isArray(curation.curatedBuiltInPaletteIds);
}

function isValidSnapshot(snapshot)
{
  return Boolean(snapshot)
    && typeof snapshot === 'object'
    && Array.isArray(snapshot.savedPalettes)
    && snapshot.savedPalettes.every(isValidPaletteRecord)
    && isValidCuration(snapshot.curation);
}

export function readCachedPaletteManagementSnapshot(storage = globalThis.localStorage, now = Date.now())
{
  const activeStorage = getStorage(storage);
  if (!activeStorage)
  {
    return null;
  }

  try
  {
    const rawValue = activeStorage.getItem(PaletteManagementCacheKey);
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
      activeStorage.removeItem?.(PaletteManagementCacheKey);
      return null;
    }

    return isValidSnapshot(parsed.snapshot) ? parsed.snapshot : null;
  }
  catch
  {
    return null;
  }
}

export function writeCachedPaletteManagementSnapshot(snapshot, storage = globalThis.localStorage, now = Date.now())
{
  const activeStorage = getStorage(storage);
  if (!activeStorage || !isValidSnapshot(snapshot))
  {
    return;
  }

  const payload = {
    expiresAt: now + PaletteManagementCacheTtlMs,
    snapshot,
  };

  try
  {
    activeStorage.setItem(PaletteManagementCacheKey, JSON.stringify(payload));
  }
  catch
  {
    // Ignore storage failures and fall back to uncached reads.
  }
}