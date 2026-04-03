import test from 'node:test';
import assert from 'node:assert/strict';

import { createSceneManagementController } from '@modules/web_frontend/settings/scenes/workflow.js';

function createPresetApi(initialEntries = {})
{
  const store = new Map(Object.entries(initialEntries));

  return {
    store,
    api: {
      async getPresetKeys({ startsWith })
      {
        return {
          keys: [...store.keys()].filter((key) => key.startsWith(startsWith)),
        };
      },
      async getPresetValue({ presetKey })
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
      async setPresetValue({ key, value })
      {
        store.set(key, value);
      },
      async removePresetValue({ key })
      {
        store.delete(key);
      },
      async getEffectCatalog()
      {
        return {
          effects: [
            {
              id: 'colorloop',
              displayName: 'ColorLoop',
              tags: ['source'],
              parameters: [],
            },
          ],
        };
      },
    },
  };
}

test('scene management workflow keeps the detail pane empty until the user selects or creates a record', async () => {
  const { api } = createPresetApi({
    'scenes/aurora': JSON.stringify({
      id: 'aurora',
      displayName: 'Aurora',
      abstractParameters: [],
      stages: [{ stageIndex: 0, effectId: 'colorloop', parameters: {} }],
    }),
  });

  const controller = createSceneManagementController(api);
  await controller.dispatch('loadSnapshot');

  assert.equal(controller.state.mode, 'empty');
  assert.equal(controller.state.selectionKey, '');
  assert.equal(controller.state.draft, null);
  assert.equal(controller.state.viewModel.savedScenes.length, 1);

  controller.destroy();
});

test('scene management workflow creates, saves, and reselects scenes through typed actions', async () => {
  const { api, store } = createPresetApi();
  const controller = createSceneManagementController(api);

  await controller.dispatch('loadSnapshot');
  controller.dispatch('startCreate');
  controller.dispatch('patchDraft', {
    id: 'aurora-breath',
    displayName: 'Aurora Breath',
    tagsText: 'ambient',
    curated: true,
    stages: [{ effectId: 'colorloop', parametersText: '{}' }],
  });

  await controller.dispatch('saveDraft');

  assert.equal(controller.state.mode, 'edit');
  assert.equal(controller.state.selectionKey, 'saved:aurora-breath');
  assert.equal(controller.state.notice, "Added 'Aurora Breath'.");
  assert.equal(store.has('scenes/aurora-breath'), true);
  assert.equal(store.has('scenes/curation'), true);

  const curation = JSON.parse(store.get('scenes/curation'));
  assert.deepEqual(curation.curatedSceneIds, ['aurora-breath']);

  controller.destroy();
});