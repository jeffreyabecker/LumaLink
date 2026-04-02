import {
  readExpiringSnapshotCache,
  writeExpiringSnapshotCache,
} from '@shell/storageSnapshotCache.js';

const SceneManagementCacheKey = 'picoled:settings:scenes:snapshot:v1';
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
  return readExpiringSnapshotCache(SceneManagementCacheKey, isValidSnapshot, storage, now);
}

export function writeCachedSceneManagementSnapshot(snapshot, storage = globalThis.localStorage, now = Date.now())
{
  writeExpiringSnapshotCache(SceneManagementCacheKey, SceneManagementCacheTtlMs, snapshot, isValidSnapshot, storage, now);
}