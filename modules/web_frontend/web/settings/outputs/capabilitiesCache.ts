import type { OutputCapabilitiesResponse } from '@shell/api/generated-client';

import { createSnapshotCache } from '@shell/management/cache';

const OutputCapabilitiesCachePrefix = 'picoled:settings:outputs';
const OutputCapabilitiesCacheEntryKey = 'capabilities:v1';
const OutputCapabilitiesCacheTtlMs = 12 * 60 * 60 * 1000;

const outputCapabilitiesCache = createSnapshotCache<OutputCapabilitiesResponse>({
  keyPrefix: OutputCapabilitiesCachePrefix,
  entryKey: OutputCapabilitiesCacheEntryKey,
  ttlMs: OutputCapabilitiesCacheTtlMs,
});

export function readCachedOutputCapabilities(storage = globalThis.localStorage, now = Date.now())
{
  return outputCapabilitiesCache.read(storage, now);
}

export function writeCachedOutputCapabilities(snapshot, storage = globalThis.localStorage, now = Date.now())
{
  return outputCapabilitiesCache.write(snapshot, storage, now);
}
