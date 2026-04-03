import test from 'node:test';
import assert from 'node:assert/strict';

import {
  readCachedOutputCapabilities,
  writeCachedOutputCapabilities,
} from '@modules/web_frontend/settings/outputs/capabilitiesCache.js';

function createStorageStub()
{
  const entries = new Map();

  return {
    getItem(key)
    {
      return entries.has(key) ? entries.get(key) : null;
    },

    setItem(key, value)
    {
      entries.set(key, value);
    },

    removeItem(key)
    {
      entries.delete(key);
    },
  };
}

test('writeCachedOutputCapabilities and readCachedOutputCapabilities round-trip valid capability snapshots', () => {
  const storage = createStorageStub();
  const snapshot = {
    schemaVersion: 1,
    capabilityVersion: 2,
    capabilities: [{ type: 'print', description: 'Native print output' }],
  };

  writeCachedOutputCapabilities(snapshot, storage, 1000);

  assert.deepEqual(readCachedOutputCapabilities(storage, 2000), snapshot);
});

test('readCachedOutputCapabilities expires stale cached snapshots', () => {
  const storage = createStorageStub();
  storage.setItem('picoled:settings:outputs:capabilities:v1', JSON.stringify({
    expiresAt: 1000,
    snapshot: {
      schemaVersion: 1,
      capabilityVersion: 2,
      capabilities: [],
    },
  }));

  assert.equal(readCachedOutputCapabilities(storage, 1001), null);
  assert.equal(storage.getItem('picoled:settings:outputs:capabilities:v1'), null);
});

test('readCachedOutputCapabilities ignores malformed cache entries', () => {
  const storage = createStorageStub();
  storage.setItem('picoled:settings:outputs:capabilities:v1', '{bad json');

  assert.equal(readCachedOutputCapabilities(storage, 1000), null);
});
