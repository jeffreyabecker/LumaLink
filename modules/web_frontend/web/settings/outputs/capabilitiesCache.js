import { StorageCache } from '@shell/storageCache.js';

const OutputCapabilitiesCachePrefix = 'picoled:settings:outputs';
const OutputCapabilitiesCacheEntryKey = 'capabilities:v1';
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
  return new StorageCache(storage, OutputCapabilitiesCachePrefix, {
    ttlMs: OutputCapabilitiesCacheTtlMs,
    validator: isValidSnapshot,
    getCurrentTime: () => now,
  }).get(OutputCapabilitiesCacheEntryKey);
}

export function writeCachedOutputCapabilities(snapshot, storage = globalThis.localStorage, now = Date.now())
{
  return new StorageCache(storage, OutputCapabilitiesCachePrefix, {
    ttlMs: OutputCapabilitiesCacheTtlMs,
    validator: isValidSnapshot,
    getCurrentTime: () => now,
  }).set(OutputCapabilitiesCacheEntryKey, snapshot);
}
