import {
  readExpiringSnapshotCache,
  writeExpiringSnapshotCache,
} from '@shell/storageSnapshotCache.js';

const OutputCapabilitiesCacheKey = 'picoled:settings:outputs:capabilities:v1';
const OutputCapabilitiesCacheTtlMs = 12 * 60 * 60 * 1000;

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
  return readExpiringSnapshotCache(OutputCapabilitiesCacheKey, isValidSnapshot, storage, now);
}

export function writeCachedOutputCapabilities(snapshot, storage = globalThis.localStorage, now = Date.now())
{
  writeExpiringSnapshotCache(OutputCapabilitiesCacheKey, OutputCapabilitiesCacheTtlMs, snapshot, isValidSnapshot, storage, now);
}
