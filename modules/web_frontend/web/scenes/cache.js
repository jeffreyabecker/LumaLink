import { StorageCache } from '@shell/storageCache.js';

const SceneManagementCachePrefix = 'picoled:settings:scenes';
const SceneManagementCacheEntryKey = 'snapshot:v1';
const SceneManagementCacheTtlMs = 24 * 60 * 60 * 1000;

function isValidSceneRecord(record)
{
  return Boolean(record)
    && typeof record === 'object'
    && typeof record.id === 'string'
    && record.id.length > 0
    && typeof record.displayName === 'string'
    && record.displayName.length > 0
    && typeof record.spec === 'object'
    && record.spec !== null
    && Array.isArray(record.spec.abstractParameters)
    && Array.isArray(record.spec.stages);
}

function isValidCuration(curation)
{
  return Boolean(curation)
    && typeof curation === 'object'
    && Number.isInteger(curation.schemaVersion)
    && Array.isArray(curation.curatedSceneIds);
}

function isValidSnapshot(snapshot)
{
  return Boolean(snapshot)
    && typeof snapshot === 'object'
    && Array.isArray(snapshot.savedScenes)
    && snapshot.savedScenes.every(isValidSceneRecord)
    && isValidCuration(snapshot.curation);
}

export function readCachedSceneManagementSnapshot(storage = globalThis.localStorage, now = Date.now())
{
  return new StorageCache(storage, SceneManagementCachePrefix, {
    ttlMs: SceneManagementCacheTtlMs,
    validator: isValidSnapshot,
    getCurrentTime: () => now,
  }).get(SceneManagementCacheEntryKey);
}

export function writeCachedSceneManagementSnapshot(snapshot, storage = globalThis.localStorage, now = Date.now())
{
  return new StorageCache(storage, SceneManagementCachePrefix, {
    ttlMs: SceneManagementCacheTtlMs,
    validator: isValidSnapshot,
    getCurrentTime: () => now,
  }).set(SceneManagementCacheEntryKey, snapshot);
}