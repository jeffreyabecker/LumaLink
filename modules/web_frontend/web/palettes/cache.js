import { createSnapshotCache } from '@shell/management/cache.js';

const PaletteManagementCachePrefix = 'picoled:settings:palettes';
const PaletteManagementCacheEntryKey = 'snapshot:v1';
const PaletteManagementCacheTtlMs = 24 * 60 * 60 * 1000;

const paletteManagementCache = createSnapshotCache({
  keyPrefix: PaletteManagementCachePrefix,
  entryKey: PaletteManagementCacheEntryKey,
  ttlMs: PaletteManagementCacheTtlMs,
  validator: isValidSnapshot,
});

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
  return paletteManagementCache.read(storage, now);
}

export function writeCachedPaletteManagementSnapshot(snapshot, storage = globalThis.localStorage, now = Date.now())
{
  return paletteManagementCache.write(snapshot, storage, now);
}