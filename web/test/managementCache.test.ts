import test from 'node:test';
import assert from 'node:assert/strict';

import { createSnapshotCache } from '../src/management/cache';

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

test('createSnapshotCache round-trips typed snapshots and supports targeted invalidation', () => {
  const storage = createStorage();
  const cache = createSnapshotCache<{ entries: Array<{ id: string }> }>({
    keyPrefix: 'picoled:test:workflow',
    entryKey: 'snapshot:v1',
    ttlMs: 1000,
  });

  const snapshot = {
    entries: [{ id: 'alpha' }],
  };

  assert.equal(cache.write(snapshot, storage, 100), true);
  assert.deepEqual(cache.read(storage, 200), snapshot);
  assert.equal(cache.delete(storage), true);
  assert.equal(cache.read(storage, 200), null);
});