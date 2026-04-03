import test from 'node:test';
import assert from 'node:assert/strict';

import { createPaletteManagementController } from '@modules/web_frontend/settings/palettes/workflow.js';

function createPresetApi(initialEntries = {}, builtInPalettes = [])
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
      async getPaletteCatalog()
      {
        return {
          palettes: builtInPalettes,
        };
      },
    },
  };
}

test('palette management workflow keeps the detail pane empty until the user selects or creates a record', async () => {
  const { api } = createPresetApi(
    {
      'palettes/stops/sunrise': JSON.stringify({
        id: 'sunrise',
        displayName: 'Sunrise',
        stops: '0,220011|255,FFE0AA',
      }),
    },
    [{ id: 'twinkle', displayName: 'Twinkle', parameters: [] }]
  );

  const controller = createPaletteManagementController(api);
  await controller.dispatch('loadSnapshot');

  assert.equal(controller.state.mode, 'empty');
  assert.equal(controller.state.selectionKey, '');
  assert.equal(controller.state.draft, null);
  assert.equal(controller.state.viewModel.savedCount, 1);
  assert.equal(controller.state.viewModel.builtInCount, 1);

  controller.dispatch('selectEntry', { selectionKey: 'builtin:twinkle' });

  assert.equal(controller.state.mode, 'readonly');
  assert.equal(controller.state.selectionKey, 'builtin:twinkle');
  assert.equal(controller.state.draft, null);

  controller.destroy();
});

test('palette management workflow saves drafts and reselects the saved record', async () => {
  const { api, store } = createPresetApi();
  const controller = createPaletteManagementController(api);

  await controller.dispatch('loadSnapshot');
  controller.dispatch('startCreate');
  controller.dispatch('patchDraft', {
    displayName: 'Aurora Stops',
    stops: '0,001122|255,99CCFF',
    curated: true,
  });

  await controller.dispatch('saveDraft');

  assert.equal(controller.state.mode, 'edit');
  assert.equal(controller.state.selectionKey, 'saved:aurora-stops');
  assert.equal(controller.state.notice, "Added 'Aurora Stops'.");
  assert.equal(store.has('palettes/stops/aurora-stops'), true);
  assert.equal(store.has('palettes/curation'), true);

  const curation = JSON.parse(store.get('palettes/curation'));
  assert.deepEqual(curation.curatedSavedPaletteIds, ['aurora-stops']);

  controller.destroy();
});
