import { createSnapshotCache } from '@shell/management/cache.js';

const OutputCapabilitiesCachePrefix = 'picoled:settings:outputs';
const OutputCapabilitiesCacheEntryKey = 'capabilities:v1';
const OutputCapabilitiesCacheTtlMs = 12 * 60 * 60 * 1000;

const outputCapabilitiesCache = createSnapshotCache({
  keyPrefix: OutputCapabilitiesCachePrefix,
  entryKey: OutputCapabilitiesCacheEntryKey,
  ttlMs: OutputCapabilitiesCacheTtlMs,
  validator: isValidSnapshot,
});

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
  return outputCapabilitiesCache.read(storage, now);
}

export function writeCachedOutputCapabilities(snapshot, storage = globalThis.localStorage, now = Date.now())
{
  return outputCapabilitiesCache.write(snapshot, storage, now);
}
