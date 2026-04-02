import test from 'node:test';
import assert from 'node:assert/strict';

import {
  readCachedSceneManagementSnapshot,
  writeCachedSceneManagementSnapshot,
} from '../../modules/web_frontend/web/scenes/cache.js';

function createStorage()
{
  const map = new Map();
  return {
    getItem(key)
    {
      return map.has(key) ? map.get(key) : null;
    },
    setItem(key, value)
    {
      map.set(key, value);
    },
    removeItem(key)
    {
      map.delete(key);
    },
  };
}

test('scene cache round-trips valid snapshots through browser storage', () =>
{
  const storage = createStorage();
  const now = Date.UTC(2026, 3, 1);
  const snapshot = {
    savedScenes: [
      {
        id: 'aurora',
        displayName: 'Aurora',
        spec: {
          id: 'aurora',
          displayName: 'Aurora',
          abstractParameters: [],
          stages: [],
        },
      },
    ],
    curation: {
      schemaVersion: 1,
      curatedSceneIds: ['aurora'],
    },
  };

  writeCachedSceneManagementSnapshot(snapshot, storage, now);

  assert.deepEqual(readCachedSceneManagementSnapshot(storage, now + 1000), snapshot);
});

test('scene cache rejects malformed snapshots', () =>
{
  const storage = createStorage();
  storage.setItem('picoled:settings:scenes:snapshot:v1', JSON.stringify({
    expiresAt: Date.UTC(2026, 3, 2),
    snapshot: {
      savedScenes: [{ id: 'broken' }],
      curation: { curatedSceneIds: [] },
    },
  }));

  assert.equal(readCachedSceneManagementSnapshot(storage, Date.UTC(2026, 3, 1)), null);
});