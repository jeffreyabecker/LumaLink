import test from 'node:test';
import assert from 'node:assert/strict';

import {
  deleteScene,
  loadSceneManagementSnapshot,
  saveScene,
} from '../../modules/web_frontend/web/scenes/service.js';

function createPresetApi(initialEntries = {})
{
  const store = new Map(Object.entries(initialEntries));

  return {
    store,
    api: {
      presets: {
        keys: {
          async get({ startsWith })
          {
            return {
              keys: [...store.keys()].filter((key) => key.startsWith(startsWith)),
            };
          },
        },
        value: {
          async get({ presetKey })
          {
            if (!store.has(presetKey))
            {
              return { found: false };
            }

            return {
              found: true,
              value: store.get(presetKey),
            };
          },
          async set({ key, value })
          {
            store.set(key, value);
          },
          async remove({ key })
          {
            store.delete(key);
          },
        },
      },
    },
  };
}

test('loadSceneManagementSnapshot prefers scenes/ over legacy composite_effects/ and falls back to legacy curation', async () =>
{
  const { api } = createPresetApi({
    'composite_effects/aurora': JSON.stringify({
      id: 'aurora',
      displayName: 'Legacy Aurora',
      description: 'Old key',
      abstractParameters: [],
      stages: [],
    }),
    'scenes/aurora': JSON.stringify({
      id: 'aurora',
      displayName: 'Aurora',
      description: 'Canonical key',
      abstractParameters: [],
      stages: [],
    }),
    'scenes/dawn': JSON.stringify({
      id: 'dawn',
      displayName: 'Dawn',
      description: 'Second scene',
      abstractParameters: [],
      stages: [],
    }),
    'composite_effects/curation': JSON.stringify({
      curatedSceneIds: ['aurora'],
    }),
  });

  const snapshot = await loadSceneManagementSnapshot(api);
  assert.deepEqual(snapshot.issues, []);
  assert.equal(snapshot.savedScenes.length, 2);
  assert.equal(snapshot.savedScenes[0].displayName, 'Aurora');
  assert.equal(snapshot.savedScenes[0].source, 'scene');
  assert.equal(snapshot.savedScenes[1].id, 'dawn');
  assert.deepEqual(snapshot.curation, {
    schemaVersion: 1,
    curatedSceneIds: ['aurora'],
  });
});

test('saveScene writes canonical scenes/ keys and removes replaced legacy entries', async () =>
{
  const { api, store } = createPresetApi({
    'scenes/legacy-wave': JSON.stringify({
      id: 'legacy-wave',
      displayName: 'Legacy Wave',
      abstractParameters: [],
      stages: [],
    }),
    'composite_effects/legacy-wave': JSON.stringify({
      id: 'legacy-wave',
      displayName: 'Legacy Wave',
      abstractParameters: [],
      stages: [],
    }),
  });

  await saveScene(api, {
    id: 'aurora-wave',
    displayName: 'Aurora Wave',
    description: 'Migrated scene',
    tags: ['ambient'],
    abstractParameters: [],
    stages: [],
  }, {
    previousId: 'legacy-wave',
    legacyId: 'legacy-wave',
  });

  assert.equal(store.has('scenes/aurora-wave'), true);
  assert.equal(store.has('scenes/legacy-wave'), false);
  assert.equal(store.has('composite_effects/legacy-wave'), false);

  const stored = JSON.parse(store.get('scenes/aurora-wave'));
  assert.equal(stored.displayName, 'Aurora Wave');
  assert.deepEqual(stored.tags, ['ambient']);
});

test('deleteScene removes canonical and legacy keys for the same scene id', async () =>
{
  const { api, store } = createPresetApi({
    'scenes/aurora': JSON.stringify({ id: 'aurora', displayName: 'Aurora', abstractParameters: [], stages: [] }),
    'composite_effects/aurora': JSON.stringify({ id: 'aurora', displayName: 'Aurora', abstractParameters: [], stages: [] }),
  });

  await deleteScene(api, 'aurora');

  assert.equal(store.has('scenes/aurora'), false);
  assert.equal(store.has('composite_effects/aurora'), false);
});