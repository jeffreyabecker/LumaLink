import test from 'node:test';
import assert from 'node:assert/strict';

import {
  readCachedPaletteManagementSnapshot,
  writeCachedPaletteManagementSnapshot,
} from '@modules/web_frontend/palettes/cache.js';

function createStorage()
{
  const store = new Map();
  return {
    getItem(key)
    {
      return store.has(key) ? store.get(key) : null;
    },
    setItem(key, value)
    {
      store.set(key, value);
    },
    removeItem(key)
    {
      store.delete(key);
    },
  };
}

test('palette cache round-trips saved palettes and curation', () => {
  const storage = createStorage();
  const snapshot = {
    savedPalettes: [
      {
        id: 'sunset',
        displayName: 'Sunset',
        stops: '0,220044|255,FFE9A3',
      },
    ],
    curation: {
      schemaVersion: 1,
      curatedSavedPaletteIds: ['sunset'],
      curatedBuiltInPaletteIds: ['lw.rainbow'],
    },
  };

  writeCachedPaletteManagementSnapshot(snapshot, storage, 1000);

  assert.deepEqual(readCachedPaletteManagementSnapshot(storage, 1500), snapshot);
  assert.equal(readCachedPaletteManagementSnapshot(storage, 1000 + (24 * 60 * 60 * 1000) + 1), null);
});