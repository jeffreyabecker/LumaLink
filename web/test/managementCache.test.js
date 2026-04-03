import test from 'node:test';
import assert from 'node:assert/strict';

import { createSnapshotCache } from '../src/management/cache.js';

function createStorage()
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

test('createSnapshotCache round-trips validated snapshots and supports targeted invalidation', () => {
  const storage = createStorage();
  const cache = createSnapshotCache({
    keyPrefix: 'picoled:test:workflow',
    entryKey: 'snapshot:v1',
    ttlMs: 1000,
    validator: (snapshot) => Array.isArray(snapshot?.entries),
  });

  const snapshot = {
    entries: [{ id: 'alpha' }],
  };

  assert.equal(cache.write(snapshot, storage, 100), true);
  assert.deepEqual(cache.read(storage, 200), snapshot);
  assert.equal(cache.delete(storage), true);
  assert.equal(cache.read(storage, 200), null);
});