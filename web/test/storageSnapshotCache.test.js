import test from 'node:test';
import assert from 'node:assert/strict';

import {
  readExpiringSnapshotCache,
  resolveSnapshotCacheStorage,
  writeExpiringSnapshotCache,
} from '../src/storageSnapshotCache.js';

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

test('resolveSnapshotCacheStorage accepts storage-like objects only', () => {
  assert.equal(resolveSnapshotCacheStorage(null), null);
  assert.equal(resolveSnapshotCacheStorage({ getItem() {} }), null);
  assert.notEqual(resolveSnapshotCacheStorage(createStorageStub()), null);
});

test('writeExpiringSnapshotCache and readExpiringSnapshotCache round-trip valid snapshots', () => {
  const storage = createStorageStub();
  const snapshot = { schemaVersion: 1, values: ['a'] };
  const validateSnapshot = (value) => Number.isInteger(value?.schemaVersion) && Array.isArray(value?.values);

  writeExpiringSnapshotCache('picoled:test:cache', 1000, snapshot, validateSnapshot, storage, 100);

  assert.deepEqual(readExpiringSnapshotCache('picoled:test:cache', validateSnapshot, storage, 500), snapshot);
});

test('readExpiringSnapshotCache expires stale snapshots and removes them', () => {
  const storage = createStorageStub();
  storage.setItem('picoled:test:cache', JSON.stringify({
    expiresAt: 1000,
    snapshot: { schemaVersion: 1 },
  }));

  assert.equal(readExpiringSnapshotCache('picoled:test:cache', () => true, storage, 1001), null);
  assert.equal(storage.getItem('picoled:test:cache'), null);
});

test('readExpiringSnapshotCache ignores malformed entries', () => {
  const storage = createStorageStub();
  storage.setItem('picoled:test:cache', '{bad json');

  assert.equal(readExpiringSnapshotCache('picoled:test:cache', () => true, storage, 1000), null);
});

test('writeExpiringSnapshotCache ignores invalid snapshots and invalid ttl values', () => {
  const storage = createStorageStub();
  writeExpiringSnapshotCache('picoled:test:cache', 0, { schemaVersion: 1 }, () => true, storage, 1000);
  writeExpiringSnapshotCache('picoled:test:cache-2', 1000, { schemaVersion: 1 }, () => false, storage, 1000);

  assert.equal(storage.getItem('picoled:test:cache'), null);
  assert.equal(storage.getItem('picoled:test:cache-2'), null);
});