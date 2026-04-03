import test from 'node:test';
import assert from 'node:assert/strict';

import { StorageCache } from '../src/storageCache.js';

function createStorageStub()
{
  const entries = new Map();

  return {
    get length()
    {
      return entries.size;
    },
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
    key(index)
    {
      return [...entries.keys()][index] ?? null;
    },
  };
}

test('StorageCache round-trips validated snapshots', () => {
  const storage = createStorageStub();
  const cache = new StorageCache(storage, 'picoled:test', {
    ttlMs: 1000,
    validator: (snapshot) => Number.isInteger(snapshot?.schemaVersion) && Array.isArray(snapshot?.values),
    getCurrentTime: () => 100,
  });

  cache.set('snapshot', { schemaVersion: 1, values: ['a'] });

  assert.deepEqual(cache.get('snapshot'), { schemaVersion: 1, values: ['a'] });
});

test('StorageCache expires stale snapshots and removes them', () => {
  const storage = createStorageStub();
  storage.setItem('picoled:test:snapshot', JSON.stringify({
    expiresAt: 1000,
    snapshot: { schemaVersion: 1 },
  }));

  const cache = new StorageCache(storage, 'picoled:test', {
    ttlMs: 1000,
    validator: () => true,
    getCurrentTime: () => 1001,
  });

  assert.equal(cache.get('snapshot'), null);
  assert.equal(storage.getItem('picoled:test:snapshot'), null);
});

test('StorageCache ignores malformed entries and invalid snapshots', () => {
  const storage = createStorageStub();
  storage.setItem('picoled:test:snapshot', '{bad json');

  const cache = new StorageCache(storage, 'picoled:test', {
    ttlMs: 1000,
    validator: (snapshot) => snapshot?.ok === true,
    getCurrentTime: () => 100,
  });

  assert.equal(cache.get('snapshot'), null);
  assert.equal(cache.set('snapshot', { ok: false }), false);
});